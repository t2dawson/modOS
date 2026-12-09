#ifndef KERNEL_INTERNAL_DEVICE_H
#define KERNEL_INTERNAL_DEVICE_H

#include <stddef.h>

#include "modos_autoconf.h"

/*
 * Internal Kernel Contract: Minimal Character Device Registry.
 *
 * Visibility: Layer 2 Kernel & Layer 3 Drivers (NEVER exposed to modos_app).
 *
 * Module-gated removability (!defined(MOD_MODULE_DEVICE)):
 *   - When kernel/device/device.c is active (MOD_MODULE_DEVICE == 1), emits
 *     normal extern declarations without redefinition conflicts.
 *   - When the device module is omitted (!defined(MOD_MODULE_DEVICE)), provides
 *     zero-overhead static inline bindings backed by a single weak console
 *     pointer (__modos_raw_console) so L0 + drivers + app works kernel-free.
 */
#ifndef MODOS_K_DEVICE_STRUCT_DEFINED
#define MODOS_K_DEVICE_STRUCT_DEFINED
typedef struct k_device {
	const char *name;
	int (*init)(void);
	int (*write)(const void *buf, size_t len);
} k_device_t;
#endif

#if !defined(MOD_MODULE_DEVICE)

/* Shared single-console pointer merged across TUs via weak linkage. */
__attribute__((weak)) const k_device_t *__modos_raw_console = NULL;

static inline int k_dev_register(const k_device_t *dev)
{
	if (dev == NULL || dev->name == NULL) {
		return -1;
	}

	if (dev->init != NULL && dev->init() < 0) {
		return -1;
	}

	if (__modos_raw_console == NULL) {
		__modos_raw_console = dev;
	}

	return 0;
}

static inline const k_device_t *k_dev_find(const char *name)
{
	(void)name;
	return __modos_raw_console;
}

#else

int k_dev_register(const k_device_t *dev);
const k_device_t *k_dev_find(const char *name);

#endif /* !MOD_MODULE_DEVICE */

#endif /* KERNEL_INTERNAL_DEVICE_H */
