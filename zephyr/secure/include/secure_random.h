/* SPDX-License-Identifier: Apache-2.0
 *
 * The one call a non-secure app can make into zephyr/secure (ztoit#76).
 */
#ifndef ZTOIT_SECURE_RANDOM_H_
#define ZTOIT_SECURE_RANDOM_H_

#include <stddef.h>
#include <stdint.h>

/* Fills buffer from the CryptoCell's hardware generator. The whole buffer must be
 * in non-secure RAM. Returns 0; -EINVAL for any other buffer; -EBUSY if called from
 * an interrupt that arrived during another call; -EIO if the generator failed. The
 * caller must not be switched out during the call. */
int secure_random(uint8_t *buffer, size_t length);

#endif
