/* SPDX-License-Identifier: Apache-2.0
 *
 * Zephyr's entropy device over the secure image's secure_random (ztoit#76).
 */
#define DT_DRV_COMPAT ztoit_secure_rng

#include <zephyr/drivers/entropy.h>
#include <zephyr/kernel.h>
#include "secure_random.h"

static int get_entropy(const struct device *dev, uint8_t *buffer, uint16_t length)
{
	ARG_UNUSED(dev);
	/* 64 bytes take the generator 46 ms: let other threads in between blocks. */
	while (length > 0) {
		uint16_t chunk = MIN(length, 64);

		/* The secure side has one stack: no other thread may enter it meanwhile. */
		k_sched_lock();
		int err = secure_random(buffer, chunk);

		k_sched_unlock();
		if (err != 0) {
			return err;
		}
		buffer += chunk;
		length -= chunk;
	}
	return 0;
}

static DEVICE_API(entropy, api) = {
	.get_entropy = get_entropy,
};

DEVICE_DT_INST_DEFINE(0, NULL, NULL, NULL, NULL, PRE_KERNEL_1, CONFIG_ENTROPY_INIT_PRIORITY, &api);
