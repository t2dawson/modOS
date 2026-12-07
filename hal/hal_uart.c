/*
 * Layer 1 HAL Early-Boot / Panic Polled UART Implementation.
 *
 * Layer boundary: Depends ONLY on Layer 0 (soc_uart.h) and Layer 1 contracts
 * (include/hal/hal_cpu.h, include/hal/hal_uart.h). ZERO includes from kernel/.
 *
 * Owns line-ending policy (\n -> \r\n) and optional IRQ-safe serialization
 * (configured via CMake -DCONFIG_UART_IRQ_SAFE) atop stateless SoC MMIO.
 */
#include <stddef.h>

#include "hal/hal_cpu.h"
#include "hal/hal_uart.h"
#include "soc_uart.h"

#ifndef CONFIG_UART_IRQ_SAFE
#define CONFIG_UART_IRQ_SAFE 1
#endif

void hal_uart_init(void)
{
	__soc_uart_init();
}

void hal_uart_putc(char c)
{
	__soc_uart_putc(c);
}

void hal_uart_puts(const char *s)
{
	if (s == NULL) {
		return;
	}

#if CONFIG_UART_IRQ_SAFE
	hal_irq_state_t key = hal_irq_save();
#endif

	while (*s != '\0') {
		if (*s == '\n') {
			hal_uart_putc('\r');
		}
		hal_uart_putc(*s++);
	}

#if CONFIG_UART_IRQ_SAFE
	hal_irq_restore(key);
#endif
}
