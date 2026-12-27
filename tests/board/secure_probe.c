/* SPDX-License-Identifier: Apache-2.0
 *
 * Test-only (ztoit#76): one deliberate offence, 3 s after boot, by a non-secure app
 * over zephyr/secure. -DSECURE_PROBE=
 *   READ    reads the secure image's RAM: expect "secure: SecureFault ... address 0x20000000"
 *   RESET   resets by software: expect a clean boot
 *   CRASH   runs an undefined instruction: expect Zephyr's own fault report, not the secure image's
 *   RANDOM  passes secure_random good and bad buffers: expect "probe: RANDOM PASS"
 */
#include <errno.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <cmsis_core.h>

#define READ  1
#define RESET 2
#define CRASH 3
#define RANDOM 4
#if SECURE_PROBE == RANDOM
#include "secure_random.h"

static uint8_t bytes[300];
#endif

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
#elif SECURE_PROBE == RANDOM
	const struct {
		uint32_t address;
		size_t length;
		int expected;
	} cases[] = {
		{0x20000000, 16, -EINVAL},           /* secure RAM */
		{0x20001ff0, 32, -EINVAL},           /* ends in the app's */
		{0x20006800, 0xffffffff, -EINVAL},   /* wraps */
		{0x20006800, 0xe0000000, -EINVAL},   /* wraps into secure RAM */
		{0x2003fff0, 17, -EINVAL},           /* one past the end of RAM */
		{0x00008000, 16, -EINVAL},           /* flash */
		{0, 16, -EINVAL},
		{(uint32_t)bytes, sizeof(bytes), 0}, /* several chunks */
		{(uint32_t)bytes, 0, 0},
	};
	bool pass = true;

	ARRAY_FOR_EACH(cases, i) {
		int got = secure_random((uint8_t *)cases[i].address, cases[i].length);

		printk("probe: 0x%08x + 0x%08x -> %d\n", cases[i].address,
		       (unsigned int)cases[i].length, got);
		pass = pass && got == cases[i].expected;
	}
	/* The last byte is written too: 8 calls all leaving it 0 is 1 in 2^64. */
	uint8_t last = 0;
	uint32_t start = k_cycle_get_32();

	for (int i = 0; i < 8; i++) {
		secure_random(bytes, sizeof(bytes));
		last |= bytes[sizeof(bytes) - 1];
	}
	printk("probe: %u bytes in %u ms\n", (unsigned int)(8 * sizeof(bytes)),
	       k_cyc_to_ms_floor32(k_cycle_get_32() - start));
	start = k_cycle_get_32();
	for (int i = 0; i < 16; i++) {
		secure_random(bytes, 4);
	}
	printk("probe: 16 times 4 bytes in %u ms\n", k_cyc_to_ms_floor32(k_cycle_get_32() - start));
	printk("probe: RANDOM %s\n", pass && last != 0 ? "PASS" : "FAIL");
#else
#error "SECURE_PROBE: READ, RESET, CRASH or RANDOM"
#endif
}
static K_TIMER_DEFINE(probe_timer, probe, NULL);

static int probe_start(void)
{
	k_timer_start(&probe_timer, K_SECONDS(3), K_NO_WAIT);
	return 0;
}
SYS_INIT(probe_start, APPLICATION, 0);
