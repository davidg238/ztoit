/* SPDX-License-Identifier: Apache-2.0 */
#ifndef ZTOIT_SECURE_FAULT_H_
#define ZTOIT_SECURE_FAULT_H_

/* Write to the console UART by polling, taking it from the app: only before
 * the app starts, or on a path that ends in a reset or a halt. */
void secure_console_write(const char *text);

/* From here on every secure exception reports itself and resets the chip. */
void secure_fault_install(void);

#endif
