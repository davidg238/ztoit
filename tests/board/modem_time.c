/* SPDX-License-Identifier: Apache-2.0
 *
 * Test-only (ztoit#80), -DMODEM_TIME=ON: does the network give the modem the time, and when?
 * Asks AT+CCLK? all the time and prints when the answer comes or goes, beside the link's state.
 * Run with tests/board/lte_open.toit, which opens and closes the link in one boot.
 */
#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <nrf_modem.h>
#include <nrf_modem_at.h>
#include "lte_link.h"

#define POLL_MS 100
#define REPORT_MS 10000

static void modem_time(void *a, void *b, void *c)
{
	char answer[64];
	int last_state = -1;
	int last_err = 1; /* No AT command returns this. */
	int64_t reported = 0;

	while (true) {
		k_msleep(POLL_MS);
		int state = lte_link_state();

		if (state != last_state) {
			printk("MODEM-TIME %lld ms: link state %d\n", k_uptime_get(), state);
			last_state = state;
		}
		if (!nrf_modem_is_initialized()) {
			continue;
		}
		int err = nrf_modem_at_cmd(answer, sizeof(answer), "AT+CCLK?");
		int64_t now = k_uptime_get();

		if (err == last_err && now - reported < REPORT_MS) {
			continue;
		}
		if (err == 0) {
			answer[strcspn(answer, "\r\n")] = '\0';
			printk("MODEM-TIME %lld ms: %s\n", now, answer);
		} else {
			printk("MODEM-TIME %lld ms: no time, type %d code %d\n", now,
			       nrf_modem_at_err_type(err), nrf_modem_at_err(err));
		}
		last_err = err;
		reported = now;
	}
}
K_THREAD_DEFINE(modem_time_thread, 2048, modem_time, NULL, NULL, NULL,
		K_LOWEST_APPLICATION_THREAD_PRIO, 0, 0);
