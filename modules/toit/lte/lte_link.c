/* SPDX-License-Identifier: Apache-2.0
 *
 * See lte_link.h. AT commands block, some for seconds, so they run on this file's
 * own work queue. up and down only say what is wanted; the work item makes it so.
 */
#include "lte_link.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/clock.h>
#include <zephyr/sys/printk.h>
#include <zephyr/sys/reboot.h>
#include <zephyr/sys/timeutil.h>
#include <modem/nrf_modem_lib.h>
#include <nrf_modem.h>
#include <nrf_modem_at.h>

/* The SIM answers some time after the radio is turned on. */
#define SIM_WAIT_MS 5000
#define SIM_POLL_MS 250

/* The network sends the time about when the modem registers (ztoit#80). Some networks never do:
 * the link then comes up without it. */
#define CLOCK_WAIT_MS 5000
#define CLOCK_POLL_MS 100

/* +CEREG's <stat>. */
#define REG_NONE      -1
#define REG_HOME      1
#define REG_DENIED    3
#define REG_ROAMING   5
#define REG_SIM_ERROR 90

static K_THREAD_STACK_DEFINE(queue_stack, 2048);
static struct k_work_q queue;
static atomic_t wanted;
static atomic_t state;
static atomic_t registration = ATOMIC_INIT(REG_NONE);
static atomic_t reject_cause;
static atomic_t reset_loop; /* The modem says so once a boot: kept until it registers. */
/* Only the work item touches these. */
static bool library_running;
static bool radio_on;

static void work_handler(struct k_work *work);
static K_WORK_DEFINE(work, work_handler);

/* In an interrupt: %MDMEV: RESET LOOP, or +CEREG: <stat>[,<tac>,<ci>,<AcT>[,<cause_type>,<reject_cause>...]] */
static void on_notification(const char *line)
{
	const char *field = line;

	if (strncmp(line, "%MDMEV: RESET LOOP", 18) == 0) {
		atomic_set(&reset_loop, 1);
		k_work_submit_to_queue(&queue, &work);
		return;
	}
	if (strncmp(line, "+CEREG: ", 8) != 0) {
		return;
	}
	for (int i = 0; i < 5 && field != NULL; i++) {
		field = strchr(field, ',');
		field = field == NULL ? NULL : field + 1;
	}
	atomic_set(&reject_cause, field == NULL ? 0 : atoi(field));
	atomic_set(&registration, atoi(line + 8));
	k_work_submit_to_queue(&queue, &work);
}

/* In an interrupt. The library forgets its open sockets when it restarts, and their
 * programs would hang or abort the VM: reboot instead. */
void nrf_modem_fault_handler(struct nrf_modem_fault_info *fault)
{
	printk("lte: modem fault 0x%x at 0x%x\n", fault->reason, fault->program_counter);
	sys_reboot(SYS_REBOOT_COLD);
}

static bool command(const char *text)
{
	int err = nrf_modem_at_printf("%s", text);

	if (err != 0) {
		printk("lte: %s failed, type %d code %d\n", text, nrf_modem_at_err_type(err),
		       nrf_modem_at_err(err));
	}
	return err == 0;
}

static bool library_start(void)
{
	if (library_running) {
		return true;
	}
	int err = nrf_modem_lib_init();

	if (err != 0) {
		printk("lte: modem library did not start: %d\n", err);
		return false;
	}
	library_running = true;
	nrf_modem_at_notif_handler_set(on_notification);
	return true;
}

static bool sim_ready(void)
{
	char answer[32];
	int err = 0;

	for (int waited = 0; waited < SIM_WAIT_MS && atomic_get(&wanted); waited += SIM_POLL_MS) {
		err = nrf_modem_at_cmd(answer, sizeof(answer), "AT+CPIN?");
		if (err == 0) {
			if (strstr(answer, "READY") != NULL) {
				return true;
			}
			/* A PIN is asked for: not supported. */
			printk("lte: the SIM wants a PIN\n");
			return false;
		}
		k_msleep(SIM_POLL_MS);
	}
	if (atomic_get(&wanted)) {
		/* type 2, code 13 is +CME ERROR: SIM failure. */
		printk("lte: no SIM ready, type %d code %d\n", nrf_modem_at_err_type(err),
		       nrf_modem_at_err(err));
	}
	return false;
}

static enum lte_state radio_start(void)
{
	atomic_set(&registration, REG_NONE);
	if (!library_start()) {
		return LTE_STATE_FAULT;
	}
	/* LTE-M only; the APN goes with the default connection. */
	if (!command("AT+CFUN=4") || !command("AT%XSYSTEMMODE=1,0,0,0") ||
	    !command("AT+CMEE=1") || !command("AT+CEREG=5") ||
	    !command("AT%MDMEV=1") ||
	    (sizeof(CONFIG_TOIT_LTE_APN) > 1 &&
	     !command("AT+CGDCONT=0,\"IP\",\"" CONFIG_TOIT_LTE_APN "\"")) ||
	    !command("AT+CFUN=1")) {
		return LTE_STATE_FAULT;
	}
	radio_on = true;
	return sim_ready() ? LTE_STATE_SEARCHING : LTE_STATE_NO_SIM;
}

static void radio_stop(void)
{
	if (radio_on && library_running) {
		command("AT+CFUN=4");
	}
	radio_on = false;
}

/* Sets the system's clock from the modem's, which keeps running while the radio is off. The
 * modem gives UTC in whole seconds: a clock that agrees to a second is left alone. */
static void clock_set(void)
{
	struct tm tm = {0};
	struct timespec now;
	int waited = 0;

	while (nrf_modem_at_scanf("AT+CCLK?", "+CCLK: \"%d/%d/%d,%d:%d:%d", &tm.tm_year, &tm.tm_mon,
				  &tm.tm_mday, &tm.tm_hour, &tm.tm_min, &tm.tm_sec) != 6) {
		if (waited >= CLOCK_WAIT_MS || !atomic_get(&wanted)) {
			printk("lte: no time from the network, the clock is not set\n");
			return;
		}
		k_msleep(CLOCK_POLL_MS);
		waited += CLOCK_POLL_MS;
	}
	tm.tm_year += 100; /* From 2000 to struct tm's 1900. */
	tm.tm_mon -= 1;

	int64_t seconds = timeutil_timegm64(&tm);

	sys_clock_gettime(SYS_CLOCK_REALTIME, &now);
	if (llabs(seconds - (int64_t)now.tv_sec) <= 1) {
		return;
	}
	now.tv_sec = seconds;
	now.tv_nsec = 0;
	if (sys_clock_settime(SYS_CLOCK_REALTIME, &now) != 0) {
		printk("lte: the clock refused the network's time\n");
		return;
	}
	printk("lte: clock set to %lld after %d ms\n", (long long)seconds, waited);
}

static enum lte_state from_registration(void)
{
	char address[48];
	int reg = atomic_get(&registration);

	if (reg == REG_SIM_ERROR) {
		return LTE_STATE_NO_SIM;
	}
	if (reg == REG_DENIED) {
		printk("lte: registration denied, cause %d\n", (int)atomic_get(&reject_cause));
		return LTE_STATE_DENIED;
	}
	if (reg != REG_HOME && reg != REG_ROAMING) {
		if (atomic_get(&reset_loop)) {
			return LTE_STATE_RESET_LOOP;
		}
		return LTE_STATE_SEARCHING;
	}
	atomic_set(&reset_loop, 0);
	if (atomic_get(&state) == LTE_STATE_UP) {
		return LTE_STATE_UP; /* A cell change, say. */
	}
	if (nrf_modem_at_scanf("AT+CGPADDR=0", "+CGPADDR: %*d,\"%47[^\"]\"", address) != 1) {
		printk("lte: registered, but no address\n");
		return LTE_STATE_SEARCHING;
	}
	printk("lte: registered%s, address %s\n", reg == REG_ROAMING ? " (roaming)" : "", address);
	clock_set();
	return LTE_STATE_UP;
}

static void work_handler(struct k_work *item)
{
	enum lte_state next;

	ARG_UNUSED(item);
	if (!atomic_get(&wanted)) {
		radio_stop();
		next = LTE_STATE_DOWN;
	} else if (atomic_get(&state) == LTE_STATE_NO_SIM) {
		return; /* Until up is called again. */
	} else if (!radio_on) {
		next = radio_start();
		if (next == LTE_STATE_SEARCHING) {
			/* It may have registered while the SIM was being asked. */
			next = from_registration();
		}
	} else {
		next = from_registration();
	}
	/* An up or down that came meanwhile has queued this item again. */
	atomic_set(&state, next);
	if (next == LTE_STATE_NO_SIM) {
		radio_stop(); /* The next up starts over and asks the SIM again. */
	}
}

void lte_link_up(void)
{
	atomic_set(&wanted, 1);
	if (atomic_get(&state) != LTE_STATE_UP) {
		atomic_set(&state, LTE_STATE_SEARCHING);
	}
	k_work_submit_to_queue(&queue, &work);
}

void lte_link_down(void)
{
	atomic_set(&wanted, 0);
	atomic_set(&state, LTE_STATE_DOWN);
	k_work_submit_to_queue(&queue, &work);
}

int lte_link_state(void)
{
	return atomic_get(&state);
}

static int lte_link_init(void)
{
	k_work_queue_start(&queue, queue_stack, K_THREAD_STACK_SIZEOF(queue_stack),
			   K_LOWEST_APPLICATION_THREAD_PRIO, NULL);
	k_thread_name_set(k_work_queue_thread_get(&queue), "lte");
	return 0;
}
SYS_INIT(lte_link_init, APPLICATION, 0);
