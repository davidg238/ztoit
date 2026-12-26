/* SPDX-License-Identifier: Apache-2.0
 *
 * Thingy:91 power-up: turn on the ADP5360's 3.3 V output and its battery charger.
 * Both are off after a power cycle. Voltages and charge limits stay at the chip's
 * own settings. Never write BUCK_CFG (0x29) or BUCK_OUTPUT (0x2A): that output is
 * this chip's supply, which is also why Zephyr's ADP5360 driver isn't used (ztoit#75).
 */
#include <zephyr/devicetree.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/init.h>
#include <zephyr/sys/printk.h>

#define PMIC_ADDR        0x46
#define PMIC_CHG_FUNC    0x07 /* bit 0: EN_CHG */
#define PMIC_BUCKBST_CFG 0x2B /* bit 0: enable, 3.3 V */
#define PMIC_ENABLE      BIT(0)

static void pmic_enable(const struct device *bus, uint8_t reg, const char *what)
{
	uint8_t before, after;
	int err = i2c_reg_read_byte(bus, PMIC_ADDR, reg, &before);

	if (err == 0) {
		err = i2c_reg_write_byte(bus, PMIC_ADDR, reg, before | PMIC_ENABLE);
	}
	if (err == 0) {
		err = i2c_reg_read_byte(bus, PMIC_ADDR, reg, &after);
	}
	if (err != 0) {
		printk("thingy91: %s: PMIC I2C error %d\n", what, err);
		return;
	}
	printk("thingy91: %s %s (0x%02x: 0x%02x -> 0x%02x)\n", what,
	       (after & PMIC_ENABLE) ? "on" : "STILL OFF", reg, before, after);
}

/* A failure is reported, not returned: the VM runs without either. */
static int thingy91_power_init(void)
{
	const struct device *bus = DEVICE_DT_GET(DT_NODELABEL(i2c2));

	if (!device_is_ready(bus)) {
		printk("thingy91: PMIC I2C bus not ready\n");
		return 0;
	}
	pmic_enable(bus, PMIC_BUCKBST_CFG, "3.3 V output");
	pmic_enable(bus, PMIC_CHG_FUNC, "battery charger");
	return 0;
}

/* After the I2C driver (CONFIG_I2C_INIT_PRIORITY). */
SYS_INIT(thingy91_power_init, POST_KERNEL, 80);
