#ifndef KERNEL_PUBLIC_IO_H
#define KERNEL_PUBLIC_IO_H

#include "modos_autoconf.h"

/*
 * Public Kernel API: Console & Character Output.
 *
 * Visibility: Layer 3 Drivers and Layer 4 User Applications (modos_app).
 *
 * Module-gated removability (!defined(MOD_MODULE_IO)):
 *   - When kernel/io/io.c is active (MOD_MODULE_IO == 1), os_puts() is a normal
 *     extern symbol implemented by the Layer 2 io module.
 *   - When the io module is omitted (!defined(MOD_MODULE_IO) and
 *     CONFIG_USERSPACE == 0), expands to a static inline direct binding that
 *     routes to __modos_raw_console (if a driver registered via .mod_init) or
 *     falls back directly to hal_uart_puts().
 */

#if !defined(MOD_MODULE_IO) && (!defined(CONFIG_USERSPACE) || !CONFIG_USERSPACE)

#include <stddef.h>

#include "_passthru/hal/hal_uart.h"

#ifndef MODOS_K_DEVICE_STRUCT_DEFINED
#define MODOS_K_DEVICE_STRUCT_DEFINED
typedef struct k_device {
	const char *name;
	int (*init)(void);
	int (*write)(const void *buf, size_t len);
} k_device_t;
#endif

__attribute__((weak)) const k_device_t *__modos_raw_console = NULL;

static inline void os_puts(const char *s)
{
	if (s == NULL) {
		return;
	}

	if (__modos_raw_console != NULL && __modos_raw_console->write != NULL) {
		size_t len = 0U;
		while (s[len] != '\0') {
			++len;
		}
		(void)__modos_raw_console->write(s, len);
		return;
	}

	hal_uart_puts(s);
}

#else

void os_puts(const char *s);

#endif /* !MOD_MODULE_IO */

#endif /* KERNEL_PUBLIC_IO_H */
