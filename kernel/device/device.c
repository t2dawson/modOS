/*
 * Layer 2 Kernel Device Registry.
 *
 * Stores pointers to statically allocated k_device_t descriptors registered
 * by Layer 3 drivers during .mod_init. Avoids libc string helpers since modOS
 * builds with -ffreestanding -nostdlib.
 */
#include <stddef.h>

#include "kernel/internal/device.h"

#define K_MAX_DEVICES 16U

static const k_device_t *s_devices[K_MAX_DEVICES];
static size_t s_device_count = 0U;

static int str_eq(const char *a, const char *b)
{
	while (*a != '\0' && *b != '\0') {
		if (*a != *b) {
			return 0;
		}
		++a;
		++b;
	}
	return (*a == *b);
}

int k_dev_register(const k_device_t *dev)
{
	if (dev == NULL || dev->name == NULL || s_device_count >= K_MAX_DEVICES) {
		return -1;
	}

	/* Reject duplicate names so lookup behavior remains deterministic. */
	if (k_dev_find(dev->name) != NULL) {
		return -1;
	}

	if (dev->init != NULL && dev->init() < 0) {
		return -1;
	}

	s_devices[s_device_count++] = dev;
	return 0;
}

const k_device_t *k_dev_find(const char *name)
{
	if (name == NULL) {
		return NULL;
	}

	for (size_t i = 0U; i < s_device_count; ++i) {
		if (str_eq(s_devices[i]->name, name)) {
			return s_devices[i];
		}
	}

	return NULL;
}
