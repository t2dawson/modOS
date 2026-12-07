#ifndef KERNEL_INTERNAL_DEVICE_H
#define KERNEL_INTERNAL_DEVICE_H

#include <stddef.h>

/*
 * Internal Kernel Contract: Minimal Character Device Registry.
 *
 * Visibility: Layer 2 Kernel & Layer 3 Drivers (NEVER exposed to modos_app).
 * Allows Layer 3 drivers to register named devices via .mod_init without
 * coupling Layer 2 kernel services (e.g., os_puts) to board driver symbols.
 */
typedef struct k_device {
	const char *name;
	int (*init)(void);
	int (*write)(const void *buf, size_t len);
} k_device_t;

int k_dev_register(const k_device_t *dev);
const k_device_t *k_dev_find(const char *name);

#endif /* KERNEL_INTERNAL_DEVICE_H */
