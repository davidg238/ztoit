/* SPDX-License-Identifier: Apache-2.0
 *
 * Test-only (ztoit#76), -DMODEM_CHECK=ON: start the modem library at boot and ask
 * for the modem's firmware version. Needs no SIM and leaves the radio off.
 */
#include <string.h>
#include <zephyr/init.h>
#include <zephyr/sys/printk.h>
#include <modem/nrf_modem_lib.h>
#include <nrf_modem_at.h>

static int modem_check(void)
{
	char answer[64];
	int err = nrf_modem_lib_init();

	if (err != 0) {
		printk("MODEM-CHECK FAIL: library start %d\n", err);
		return 0;
	}
	err = nrf_modem_at_cmd(answer, sizeof(answer), "AT+CGMR");
	if (err != 0) {
		printk("MODEM-CHECK FAIL: AT+CGMR %d\n", err);
		return 0;
	}
	answer[strcspn(answer, "\r\n")] = '\0';
	printk("MODEM-CHECK PASS: firmware %s\n", answer);
	return 0;
}
SYS_INIT(modem_check, APPLICATION, 90);
