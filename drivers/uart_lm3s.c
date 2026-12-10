/*
 * Layer 3 Device Driver: Console over UART0 (temporary bridge prior to Layer 3 refactor).
 *
 * Layer boundary: Depends ONLY on common/module.h, Layer 1 HAL contracts
 * (hal/hal_cpu.h, hal/hal_uart.h), and Layer 2 public device contract
 * (kernel/public/device.h). ZERO kernel/internal/ or Layer 0 includes.
 *
 * Auto-registers `"console"` via MOD_INIT_DRIVER (.mod_init.2) using
 * k_device_ops_t (`ops->write`) so both kernel/io and inline !MOD_HAS_IO
 * pass-throughs dispatch through this driver cleanly.
 */
#include <stddef.h>

#include "common/module.h"
#include "hal/hal_cpu.h"
#include "hal/hal_uart.h"
#include "kernel/public/device.h"

static int uart_lm3s_write(void *priv, const void *buf, size_t len)
{
	(void)priv;

	if (buf == NULL) {
		return -1;
	}

	const char *bytes = (const char *)buf;

#if defined(CONFIG_UART_IRQ_SAFE) && CONFIG_UART_IRQ_SAFE
	hal_irq_state_t key = hal_irq_save();
#endif

	for (size_t i = 0U; i < len; ++i) {
		if (bytes[i] == '\n') {
			hal_uart_putc('\r');
		}
		hal_uart_putc(bytes[i]);
	}

#if defined(CONFIG_UART_IRQ_SAFE) && CONFIG_UART_IRQ_SAFE
	hal_irq_restore(key);
#endif

	return (int)len;
}

static const k_device_ops_t uart0_ops = {
	.open  = NULL,
	.close = NULL,
	.read  = NULL,
	.write = uart_lm3s_write,
	.ioctl = NULL,
	.mmap  = NULL,
};

/* Stored in writable .data so k_dev_register() can link `next` in place. */
static k_device_t uart0_device = {
	.name = "console",
	.priv = NULL,
	.ops  = &uart0_ops,
	.next = NULL,
};

static void uart_lm3s_init(void)
{
	hal_uart_init();
	(void)k_dev_register(&uart0_device);
}

/* Placed in .mod_init.2 (or .mod_meta when built DYNAMIC). */
MOD_INIT_DRIVER(uart_lm3s_init);
