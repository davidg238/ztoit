# SPDX-License-Identifier: Apache-2.0

# Not in the secure image (zephyr/secure): it has no drivers.
if(CONFIG_I2C)
  zephyr_library()
  zephyr_library_sources(board.c)
endif()
