/* SPDX-License-Identifier: Apache-2.0
 *
 * Test-only (ztoit#76): one deliberate offence, 3 s after boot, by a non-secure app
 * over zephyr/secure. -DSECURE_PROBE=
 *   READ    reads the secure image's RAM: expect "secure: SecureFault ... address 0x20000000"
 *   RESET   resets by software: expect a clean boot
 *   CRASH   runs an undefined instruction: expect Zephyr's own fault report, not the secure image's
 */
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <cmsis_core.h>

#define READ  1
#define RESET 2
#define CRASH 3

static void probe(struct k_timer *timer)
{
	ARG_UNUSED(timer);
	printk("probe: go\n");
#if SECURE_PROBE == READ
	printk("probe: NOT STOPPED, read 0x%08x\n", *(volatile uint32_t *)0x20000000);
#elif SECURE_PROBE == RESET
	NVIC_SystemReset();
#elif SECURE_PROBE == CRASH
	__asm__ volatile("udf #0");
#else
#error "SECURE_PROBE: READ, RESET or CRASH"
#endif
}
static K_TIMER_DEFINE(probe_timer, probe, NULL);

static int probe_start(void)
{
	k_timer_start(&probe_timer, K_SECONDS(3), K_NO_WAIT);
	return 0;
}
SYS_INIT(probe_start, APPLICATION, 0);
