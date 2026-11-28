/* Test-only (ztoit#62): empties the emulated UART's TX FIFO after every
 * write, so that the Toit uart tests (tests/qemu/uart-test.toit) can send
 * more than the FIFO holds. Built when the devicetree has a `zephyr,uart-emul`
 * (zephyr/boards/qemu_riscv32.overlay), the QEMU test build only.
 *
 * With `loopback` the emulator copies each byte written to its RX FIFO as
 * well, but in the interrupt-driven API it never empties its TX FIFO: once
 * that is full (tx-fifo-size, 256 bytes), TX-ready stays false for good. A
 * real UART's FIFO empties onto the wire.
 */
#include <zephyr/device.h>
#include <zephyr/drivers/serial/uart_emul.h>
#include <zephyr/init.h>

static void drain(const struct device *dev, size_t size, void *user_data)
{
	uart_emul_flush_tx_data(dev);
}

static int drain_init(void)
{
	const struct device *dev = DEVICE_DT_GET(DT_NODELABEL(uart_emul0));

	if (!device_is_ready(dev)) {
		return -ENODEV;
	}
	uart_emul_callback_tx_data_ready_set(dev, drain, NULL);
	return 0;
}

SYS_INIT(drain_init, APPLICATION, 0);
