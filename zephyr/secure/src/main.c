/* SPDX-License-Identifier: Apache-2.0
 *
 * The secure image under a non-secure ztoit app (ztoit#76). Nordic's modem
 * library runs only non-secure, so something secure must boot first. This gives
 * the app the chip, except this image's own flash and RAM and the CryptoCell,
 * and jumps to it. It isolates nothing worth protecting.
 */
#include <arm_cmse.h>
#include <zephyr/kernel.h>
#include <cmsis_core.h>
#include <hal/nrf_spu.h>
#include "fault.h"
#include "layout.h"
#include "random.h"

BUILD_ASSERT(APP_START % FLASH_REGION == 0 && SECURE_RAM % RAM_REGION == 0,
	     "the split must fall on SPU region boundaries");

#define PERM_ALL (NRF_SPU_MEM_PERM_READ | NRF_SPU_MEM_PERM_WRITE | NRF_SPU_MEM_PERM_EXECUTE)

typedef void (*app_entry_t)(void) __attribute__((cmse_nonsecure_call));

static void give_memory(void)
{
	for (uint32_t i = 0; i < FLASH_BYTES / FLASH_REGION; i++) {
		bool secure = i < APP_START / FLASH_REGION;

		nrf_spu_flashregion_set(NRF_SPU_S, i, secure, PERM_ALL, false);
	}
	for (uint32_t i = 0; i < RAM_BYTES / RAM_REGION; i++) {
		bool secure = i < SECURE_RAM / RAM_REGION;

		nrf_spu_ramregion_set(NRF_SPU_S, i, secure, PERM_ALL, false);
	}
}

/* The entry point of secure_random: the linker puts it at the end of our flash region. */
static void give_secure_calls(void)
{
	extern char __nsc_size[];
	uint32_t size = (uint32_t)__nsc_size;

	nrf_spu_flashnsc_set(NRF_SPU_S, 0, (nrf_spu_nsc_size_t)(LOG2(size) - 4),
			     APP_START / FLASH_REGION - 1, false);
}

static void give_peripherals(void)
{
	for (uint32_t id = 0; id < ARRAY_SIZE(NRF_SPU_S->PERIPHID); id++) {
		uint32_t perm = NRF_SPU_S->PERIPHID[id].PERM;
		uint32_t mapping = (perm & SPU_PERIPHID_PERM_SECUREMAPPING_Msk) >>
				   SPU_PERIPHID_PERM_SECUREMAPPING_Pos;

		/* The others are fixed in hardware: always secure or never. */
		if ((perm & SPU_PERIPHID_PERM_PRESENT_Msk) != 0 &&
		    (mapping == SPU_PERIPHID_PERM_SECUREMAPPING_UserSelectable ||
		     mapping == SPU_PERIPHID_PERM_SECUREMAPPING_Split)) {
			nrf_spu_peripheral_set(NRF_SPU_S, id, false, false, false);
		}
	}
	nrf_spu_dppi_config_set(NRF_SPU_S, 0, 0, false);
	nrf_spu_gpio_config_set(NRF_SPU_S, 0, 0, false);
	/* The modem's own bus accesses. */
	nrf_spu_extdomain_set(NRF_SPU_S, 0, false, false);
}

static void give_core(void)
{
	/* No SAU on this chip: the SPU alone decides. */
	SAU->CTRL = SAU_CTRL_ALLNS_Msk;
	for (size_t i = 0; i < ARRAY_SIZE(NVIC->ITNS); i++) {
		NVIC->ITNS[i] = UINT32_MAX;
	}
	NVIC_ClearTargetState(SPU_IRQn);
	NVIC_ClearTargetState(CRYPTOCELL_IRQn);
	/* The FPU, for the app too. */
	SCB->NSACR |= BIT(10) | BIT(11);

	/* HardFault, BusFault and NMI go to the app, and it may reset the chip. */
	uint32_t aircr = SCB->AIRCR & ~(SCB_AIRCR_VECTKEY_Msk | SCB_AIRCR_SYSRESETREQS_Msk);

	SCB->AIRCR = aircr | (0x5FAUL << SCB_AIRCR_VECTKEY_Pos) | SCB_AIRCR_BFHFNMINS_Msk;
}

static bool app_present(uint32_t stack, uint32_t entry)
{
	return stack > RAM_START + SECURE_RAM && stack <= RAM_START + RAM_BYTES &&
	       entry > APP_START && entry < FLASH_BYTES;
}

int main(void)
{
	const uint32_t *app = (const uint32_t *)APP_START;
	uint32_t stack = app[0];
	uint32_t entry = app[1];

	if (!app_present(stack, entry)) {
		secure_console_write("\r\nsecure: no app at 0x8000\r\n");
		while (true) {
			__WFE();
		}
	}
	/* On an error the app still boots; secure_random then fails. */
	if (random_init() != 0) {
		secure_console_write("\r\nsecure: no random generator\r\n");
	}
	give_memory();
	give_secure_calls();
	give_peripherals();
	give_core();
	secure_fault_install();

	SCB_NS->VTOR = APP_START;
	__TZ_set_MSP_NS(stack);
	__TZ_set_CONTROL_NS(0);
	__set_BASEPRI(0);
	__enable_irq();
	__DSB();
	__ISB();
	((app_entry_t)(entry & ~1UL))();
	CODE_UNREACHABLE;
}
