#ifndef KERNEL_PUBLIC_DEVICE_H
#define KERNEL_PUBLIC_DEVICE_H

/*
 * Capability: PROVIDES_EXCLUSIVE DEVICE
 *
 * Public Kernel Contract: Extensible Device Model & Intrusive Registry.
 *
 * Visibility: Layer 2 (kernel/), Layer 3 (drivers/), and Layer 4 (apps/).
 * Promoting `device.h` to `include/kernel/public/` keeps `include/kernel/internal/`
 * 100% private to Layer 2 while letting Layer 3 drivers and kernel-less builds
 * share one uniform `k_device_ops_t` contract.
 *
 * Capability-gated removability (MOD_HAS_DEVICE):
 *   - When `MOD_HAS_DEVICE == 1` (`kernel/device` active), emits extern
 *     declarations backed by `kernel/device/device.c`.
 *   - When `MOD_HAS_DEVICE == 0` (e.g., `MOD_KERNEL=none`), provides
 *     zero-overhead `static inline` intrusive-list registration and lookup
 *     backed by a single weak `.bss` head pointer (`__modos_inline_dev_head`),
 *     supporting unlimited static/dynamic devices with zero fixed array caps
 *     and zero Layer 0 `runtime.c` coupling.
 */

#include <stddef.h>
#include <stdint.h>

#include "modos_autoconf.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Bus- and address-agnostic probe binding descriptor passed to portable Layer 3
 * drivers so a single driver can bind across I2C, SPI, UART, or MMIO targets.
 */
typedef struct os_dev_bind {
	const char *name;       /* Logical device name (e.g. "console", "imu0"). */
	const char *compatible; /* Hardware/protocol match string. */
	int         bus_handle; /* Bound os_bus_t handle (-1 if MMIO or virtual). */
	uintptr_t   addr;       /* Bus target address or MMIO handle (0 if N/A). */
	uint32_t    irq;        /* Optional hardware IRQ number (0 if polled). */
} os_dev_bind_t;

/*
 * Extensible character/block/MMIO device operations table.
 * Unimplemented operations MUST remain NULL.
 */
typedef struct k_device_ops {
	int (*open)(void *priv);
	int (*close)(void *priv);
	int (*read)(void *priv, void *buf, size_t len);
	int (*write)(void *priv, const void *buf, size_t len);
	int (*ioctl)(void *priv, uint32_t cmd, uintptr_t arg);
	int (*mmap)(void *priv, uintptr_t offset, size_t len, void **out_vaddr);
} k_device_ops_t;

/*
 * Intrusive device node (must reside in writable `.data`/`.bss` RAM so `next`
 * can be linked and unlinked in place without dynamic allocation).
 */
typedef struct k_device {
	const char           *name;
	void                 *priv;
	const k_device_ops_t *ops;
	struct k_device      *next;
} k_device_t;

#if defined(MOD_HAS_DEVICE) && MOD_HAS_DEVICE

int k_dev_register(k_device_t *dev);
int k_dev_unregister(k_device_t *dev);
const k_device_t *k_dev_find(const char *name);

#else /* !MOD_HAS_DEVICE: inline intrusive linked list via weak .bss head. */

__attribute__((weak)) k_device_t *__modos_inline_dev_head;

static inline int _k_dev_str_eq(const char *a, const char *b)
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

static inline const k_device_t *k_dev_find(const char *name)
{
	if (name == NULL) {
		return NULL;
	}

	for (k_device_t *cur = __modos_inline_dev_head;
	     cur != NULL;
	     cur = cur->next) {
		if (cur->name != NULL && _k_dev_str_eq(cur->name, name)) {
			return cur;
		}
	}

	return NULL;
}

static inline int k_dev_register(k_device_t *dev)
{
	if (dev == NULL || dev->name == NULL || dev->ops == NULL) {
		return -1;
	}

	for (k_device_t *cur = __modos_inline_dev_head;
	     cur != NULL;
	     cur = cur->next) {
		if (cur == dev ||
		    (cur->name != NULL && _k_dev_str_eq(cur->name, dev->name))) {
			return -1;
		}
	}

	dev->next = __modos_inline_dev_head;
	__modos_inline_dev_head = dev;
	return 0;
}

static inline int k_dev_unregister(k_device_t *dev)
{
	if (dev == NULL) {
		return -1;
	}

	k_device_t **link = &__modos_inline_dev_head;
	while (*link != NULL) {
		if (*link == dev) {
			*link = dev->next;
			dev->next = NULL;
			return 0;
		}
		link = &(*link)->next;
	}

	return -1;
}

#endif /* MOD_HAS_DEVICE */

#ifdef __cplusplus
}
#endif

#endif /* KERNEL_PUBLIC_DEVICE_H */
