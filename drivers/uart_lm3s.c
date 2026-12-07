/*
 * Layer 3 Device Driver: LM3S6965 UART0 ("uart0").
 *
 * Layer boundary: Depends ONLY on Layer 1 HAL contracts (hal/hal_cpu.h,
 * hal/hal_uart.h) and Layer 2 internal contracts (device.h, kernel_config.h,
 * module.h). Never reaches directly into Layer 0 SoC registers.
 *
 * Auto-registers via MOD_INIT_DRIVER (.mod_init.2) during kernel_boot() so
 * Layer 2 I/O (os_puts) routes to this driver without hardcoded symbol calls.
 */
#include <stddef.h>

#include "hal/hal_cpu.h"
#include "hal/hal_uart.h"
#include "kernel/internal/device.h"
#include "kernel/internal/kernel_config.h"
#include "kernel/internal/module.h"

static int uart_lm3s_hw_init(void)
{
	hal_uart_init();
	return 0;
}

static int uart_lm3s_write(const void *buf, size_t len)
{
	if (buf == NULL) {
		return -1;
	}

	const char *bytes = (const char *)buf;

#if CONFIG_UART_IRQ_SAFE
	hal_irq_state_t key = hal_irq_save();
#endif

	for (size_t i = 0U; i < len; ++i) {
		if (bytes[i] == '\n') {
			hal_uart_putc('\r');
		}
		hal_uart_putc(bytes[i]);
	}

#if CONFIG_UART_IRQ_SAFE
	hal_irq_restore(key);
#endif

	return (int)len;
}

static const k_device_t uart0_device = {
	.name  = "uart0",
	.init  = uart_lm3s_hw_init,
	.write = uart_lm3s_write,
};

static void uart_lm3s_init(void)
{
	(void)k_dev_register(&uart0_device);
}

/* Placed in .mod_init.2 so it runs after early hooks and before subsystems. */
MOD_INIT_DRIVER(uart_lm3s_init);
