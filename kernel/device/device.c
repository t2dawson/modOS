/*
 * Capability: PROVIDES_EXCLUSIVE DEVICE
 *
 * Layer 2 Kernel Device Registry (kernel/device/device.c).
 *
 * Layer boundary: Includes ONLY common/module.h, Layer 1 hal/hal_cpu.h, and
 * Layer 2 kernel/public/device.h.
 *
 * Maintains an unlimited intrusive singly linked list of registered k_device_t
 * nodes with zero fixed array caps and zero dynamic memory allocation. List
 * mutations and traversals are serialized via hal_irq_save()/hal_irq_restore()
 * so runtime/dynamic driver registration and unloading are IRQ- and preempt-safe.
 */
#include <stddef.h>

#include "common/module.h"
#include "hal/hal_cpu.h"
#include "kernel/public/device.h"

static k_device_t *s_dev_head = NULL;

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

static const k_device_t *dev_find_impl(const char *name)
{
	if (name == NULL) {
		return NULL;
	}

	hal_irq_state_t key = hal_irq_save();
	for (k_device_t *cur = s_dev_head; cur != NULL; cur = cur->next) {
		if (cur->name != NULL && str_eq(cur->name, name)) {
			hal_irq_restore(key);
			return cur;
		}
	}
	hal_irq_restore(key);

	return NULL;
}

static int dev_register_impl(k_device_t *dev)
{
	if (dev == NULL || dev->name == NULL || dev->ops == NULL) {
		return -1;
	}

	hal_irq_state_t key = hal_irq_save();

	/* Guard against duplicate node pointer or duplicate device name. */
	for (k_device_t *cur = s_dev_head; cur != NULL; cur = cur->next) {
		if (cur == dev ||
		    (cur->name != NULL && str_eq(cur->name, dev->name))) {
			hal_irq_restore(key);
			return -1;
		}
	}

	dev->next = s_dev_head;
	s_dev_head = dev;
	hal_irq_restore(key);
	return 0;
}

static int dev_unregister_impl(k_device_t *dev)
{
	if (dev == NULL) {
		return -1;
	}

	hal_irq_state_t key = hal_irq_save();
	k_device_t **link = &s_dev_head;
	while (*link != NULL) {
		if (*link == dev) {
			*link = dev->next;
			dev->next = NULL;
			hal_irq_restore(key);
			return 0;
		}
		link = &(*link)->next;
	}
	hal_irq_restore(key);

	return -1;
}

/* Zero-overhead contract symbol bindings (type-checked via __typeof__). */
MOD_FUNC_IMPL(k_dev_find, dev_find_impl);
MOD_FUNC_IMPL(k_dev_register, dev_register_impl);
MOD_FUNC_IMPL(k_dev_unregister, dev_unregister_impl);
