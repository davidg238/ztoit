/* SPDX-License-Identifier: Apache-2.0
 *
 * secure_random (include/secure_random.h) on Nordic's CC310 library.
 */
#include <arm_cmse.h>
#include <errno.h>
#include <stdbool.h>
#include <string.h>
#include <zephyr/sys/util.h>
#include <nrf_cc3xx_platform.h>
#include <nrf_cc3xx_platform_entropy.h>
#include "layout.h"
#include "random.h"
#include "secure_random.h"

static bool ready;

int random_init(void)
{
	nrf_cc3xx_platform_abort_init();
	int err = nrf_cc3xx_platform_init_no_rng();

	ready = err == 0;
	return err;
}

/* Subtracts instead of adding, so no length can wrap. */
static bool in_app_ram(const uint8_t *buffer, size_t length)
{
	uintptr_t start = (uintptr_t)buffer;

	return start >= RAM_START + SECURE_RAM && start < RAM_START + RAM_BYTES &&
	       length <= RAM_START + RAM_BYTES - start;
}

/* The generator makes a block of up to 64 bytes in 46 ms, however few are asked for:
 * what a call leaves over serves the next. Bytes are cleared as they are handed out. */
static uint8_t pool[64];
static size_t pooled;

__attribute__((cmse_nonsecure_entry)) int secure_random(uint8_t *buffer, size_t length)
{
	static volatile bool busy;
	int result = 0;

	if (!in_app_ram(buffer, length)) {
		return -EINVAL;
	}
	if (!ready) {
		return -EIO;
	}
	if (busy) {
		return -EBUSY;
	}
	busy = true;
	while (length > 0) {
		if (pooled == 0 &&
		    (nrf_cc3xx_platform_entropy_get(pool, sizeof(pool), &pooled) != 0 ||
		     pooled == 0 || pooled > sizeof(pool))) {
			pooled = 0;
			result = -EIO;
			break;
		}
		size_t count = MIN(length, pooled);

		pooled -= count;
		memcpy(buffer, &pool[pooled], count);
		memset(&pool[pooled], 0, count);
		buffer += count;
		length -= count;
	}
	busy = false;
	return result;
}

/* The library's hooks for an RTOS: this image has no threads. */
void nrf_cc3xx_platform_mutex_init(void)
{
}

static void aborted(char const *const reason)
{
	ARG_UNUSED(reason);
	ready = false;
}

void nrf_cc3xx_platform_abort_init(void)
{
	static const nrf_cc3xx_platform_abort_apis_t apis = {.abort_fn = aborted};

	nrf_cc3xx_platform_set_abort(&apis);
}
