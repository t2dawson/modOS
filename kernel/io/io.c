/*
 * Layer 2 Public I/O Service (os_puts).
 *
 * Implements the public contract in include/kernel/public/io.h.
 * Routes output through the registered Layer 3 "uart0" device when available,
 * and falls back to Layer 1 early-boot hal_uart_puts() when no driver is built.
 */
#include <stddef.h>

#include "hal/hal_uart.h"
#include "kernel/internal/device.h"
#include "kernel/public/io.h"

static size_t str_len(const char *s)
{
	size_t len = 0U;
	while (s[len] != '\0') {
		++len;
	}
	return len;
}

void os_puts(const char *s)
{
	if (s == NULL) {
		return;
	}

	const k_device_t *uart_dev = k_dev_find("uart0");
	if (uart_dev != NULL && uart_dev->write != NULL) {
		(void)uart_dev->write(s, str_len(s));
		return;
	}

	/* Early-boot / driverless fallback to Layer 1 polled UART. */
	hal_uart_puts(s);
}
