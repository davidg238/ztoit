/* SPDX-License-Identifier: Apache-2.0
 *
 * The addresses Nordic's modem glue expects from its partition manager, taken from
 * the board's modem_ram node instead (ztoit#76): control, then send, then receive.
 */
#ifndef ZTOIT_PM_CONFIG_H_
#define ZTOIT_PM_CONFIG_H_

#include <zephyr/devicetree.h>
#include <zephyr/toolchain.h>

#define PM_NRF_MODEM_LIB_SRAM_ADDRESS DT_REG_ADDR(DT_NODELABEL(modem_ram))
#define PM_NRF_MODEM_LIB_SRAM_SIZE    DT_REG_SIZE(DT_NODELABEL(modem_ram))
#define PM_NRF_MODEM_LIB_CTRL_ADDRESS PM_NRF_MODEM_LIB_SRAM_ADDRESS
#define PM_NRF_MODEM_LIB_TX_ADDRESS \
	(PM_NRF_MODEM_LIB_CTRL_ADDRESS + CONFIG_NRF_MODEM_LIB_SHMEM_CTRL_SIZE)
#define PM_NRF_MODEM_LIB_RX_ADDRESS \
	(PM_NRF_MODEM_LIB_TX_ADDRESS + CONFIG_NRF_MODEM_LIB_SHMEM_TX_SIZE)

BUILD_ASSERT(CONFIG_NRF_MODEM_LIB_SHMEM_CTRL_SIZE + CONFIG_NRF_MODEM_LIB_SHMEM_TX_SIZE +
		     CONFIG_NRF_MODEM_LIB_SHMEM_RX_SIZE <= PM_NRF_MODEM_LIB_SRAM_SIZE,
	     "the modem's shares do not fit the board's modem_ram");

#endif
