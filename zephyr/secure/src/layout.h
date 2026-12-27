/* SPDX-License-Identifier: Apache-2.0
 *
 * The split between this image and the app, from the devicetree.
 */
#ifndef ZTOIT_SECURE_LAYOUT_H_
#define ZTOIT_SECURE_LAYOUT_H_

#include <zephyr/devicetree.h>
#include <zephyr/sys/util.h>

#define FLASH_REGION CONFIG_NRF_SPU_FLASH_REGION_SIZE
#define RAM_REGION   CONFIG_NRF_SPU_RAM_REGION_SIZE
#define FLASH_BYTES  DT_REG_SIZE(DT_NODELABEL(flash0))
#define RAM_START    DT_REG_ADDR(DT_NODELABEL(sram0))
#define RAM_BYTES    KB(256)
#define APP_START    DT_REG_SIZE(DT_NODELABEL(secure_partition))
#define SECURE_RAM   DT_REG_SIZE(DT_NODELABEL(sram0))

#endif
