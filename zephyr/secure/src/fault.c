/* SPDX-License-Identifier: Apache-2.0
 *
 * What the secure side does once the app runs: report a security violation and
 * reset. HardFault, BusFault and NMI are the app's (main.c).
 */
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <cmsis_core.h>
#include <hal/nrf_gpio.h>
#include <hal/nrf_spu.h>
#include <hal/nrf_uarte.h>
#include "fault.h"

#define CONSOLE_TX_PIN 18
#define UARTE0_ID      8 /* bits 12-17 of its address */

void secure_console_write(const char *text)
{
	static char buffer[64]; /* EasyDMA reads RAM only. */
	size_t left = strlen(text);

	nrf_spu_peripheral_set(NRF_SPU_S, UARTE0_ID, true, true, false);
	nrf_spu_gpio_config_set(NRF_SPU_S, 0, BIT(CONSOLE_TX_PIN), false);
	nrf_uarte_disable(NRF_UARTE0_S);
	nrf_uarte_int_disable(NRF_UARTE0_S, UINT32_MAX);
	nrf_gpio_pin_set(CONSOLE_TX_PIN);
	nrf_gpio_cfg_output(CONSOLE_TX_PIN);
	nrf_uarte_txrx_pins_set(NRF_UARTE0_S, CONSOLE_TX_PIN, NRF_UARTE_PSEL_DISCONNECTED);
	nrf_uarte_hwfc_pins_disconnect(NRF_UARTE0_S);
	nrf_uarte_baudrate_set(NRF_UARTE0_S, NRF_UARTE_BAUDRATE_115200);
	nrf_uarte_enable(NRF_UARTE0_S);
	while (left > 0) {
		size_t chunk = MIN(left, sizeof(buffer));

		memcpy(buffer, text, chunk);
		nrf_uarte_event_clear(NRF_UARTE0_S, NRF_UARTE_EVENT_ENDTX);
		nrf_uarte_tx_buffer_set(NRF_UARTE0_S, (const uint8_t *)buffer, chunk);
		nrf_uarte_task_trigger(NRF_UARTE0_S, NRF_UARTE_TASK_STARTTX);
		while (!nrf_uarte_event_check(NRF_UARTE0_S, NRF_UARTE_EVENT_ENDTX)) {
		}
		text += chunk;
		left -= chunk;
	}
}

static void write_hex(const char *label, uint32_t value)
{
	char digits[] = "0x00000000";

	for (int i = 0; i < 8; i++) {
		digits[9 - i] = "0123456789abcdef"[(value >> (4 * i)) & 0xf];
	}
	secure_console_write(label);
	secure_console_write(digits);
}

__attribute__((used)) static void secure_fault_report(uint32_t exc_return)
{
	uint32_t vector = __get_IPSR();
	uint32_t status = SCB->SFSR;
	uint32_t address = SCB->SFAR;
	bool from_app = (exc_return & EXC_RETURN_S) == 0;

	secure_console_write(vector == 7 ? "\r\nsecure: SecureFault" : "\r\nsecure: exception");
	write_hex(" vector ", vector);
	write_hex(" SFSR ", status);
	if (status & SCB_SFSR_SFARVALID_Msk) {
		write_hex(" address ", address);
	}
	if (vector == 16 + SPU_IRQn) {
		/* A DMA or bus access the CPU did not make itself. */
		write_hex(" SPU ram ", NRF_SPU_S->EVENTS_RAMACCERR);
		write_hex(" flash ", NRF_SPU_S->EVENTS_FLASHACCERR);
		write_hex(" peripheral ", NRF_SPU_S->EVENTS_PERIPHACCERR);
	}
	if (from_app) {
		bool thread = (exc_return & EXC_RETURN_MODE) != 0;
		bool process = thread && (__TZ_get_CONTROL_NS() & CONTROL_SPSEL_Msk);
		const uint32_t *frame = (const uint32_t *)(process ? __TZ_get_PSP_NS()
								    : __TZ_get_MSP_NS());

		write_hex(" app pc ", frame[6]);
	}
	secure_console_write("; reset\r\n");
	NVIC_SystemReset();
}

__attribute__((naked)) static void secure_exception(void)
{
	__asm__ volatile("mov r0, lr\n\tb secure_fault_report");
}

/* The initial stack entry is never used: this table only serves exceptions. */
static void (*const vectors[16 + SPU_IRQn + 1])(void) __aligned(128) = {
	[1 ... 16 + SPU_IRQn] = secure_exception,
};

void secure_fault_install(void)
{
	SCB->VTOR = (uint32_t)vectors;
	__DSB();
	SCB->SHCSR |= SCB_SHCSR_SECUREFAULTENA_Msk | SCB_SHCSR_USGFAULTENA_Msk |
		      SCB_SHCSR_MEMFAULTENA_Msk;
	NVIC_SetPriority(SecureFault_IRQn, 0);
	nrf_spu_event_clear(NRF_SPU_S, NRF_SPU_EVENT_RAMACCERR);
	nrf_spu_event_clear(NRF_SPU_S, NRF_SPU_EVENT_FLASHACCERR);
	nrf_spu_event_clear(NRF_SPU_S, NRF_SPU_EVENT_PERIPHACCERR);
	nrf_spu_int_enable(NRF_SPU_S, NRF_SPU_INT_RAMACCERR_MASK | NRF_SPU_INT_FLASHACCERR_MASK |
				      NRF_SPU_INT_PERIPHACCERR_MASK);
	NVIC_ClearPendingIRQ(SPU_IRQn);
	NVIC_EnableIRQ(SPU_IRQn);
}
