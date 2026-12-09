#ifndef HAL_UART_H
#define HAL_UART_H

#include "modos_autoconf.h"

/*
 * Layer 1 Hardware Abstraction Contract: Early-Boot / Panic Polled Serial.
 *
 * Visibility: Layer 1 (hal/), Layer 2 (kernel/), and Layer 3 (drivers/).
 *
 * Granular removability:
 *   - When MOD_MODULE_HAL_UART (or MOD_MODULE_HAL) is enabled, emits normal
 *     extern declarations backed by hal/hal_uart.c.
 *   - When omitted, provides static inline pass-throughs directly to Layer 0
 *     __soc_uart_* primitives, including multi-call hal_uart_puts() with
 *     \n -> \r\n normalization and optional CONFIG_UART_IRQ_SAFE locking.
 */

#if defined(MOD_MODULE_HAL_UART) || defined(MOD_MODULE_HAL)

void hal_uart_init(void);
void hal_uart_putc(char c);
void hal_uart_puts(const char *s);

#else /* Granular pass-through: hal_uart omitted -> inline to Layer 0 __soc_uart_*. */

#include <stddef.h>

#include "hal_cpu.h"
#include "_passthru/soc/soc_uart.h"

static inline void hal_uart_init(void)
{
	__soc_uart_init();
}

static inline void hal_uart_putc(char c)
{
	__soc_uart_putc(c);
}

static inline void hal_uart_puts(const char *s)
{
	if (s == NULL) {
		return;
	}

#if defined(CONFIG_UART_IRQ_SAFE) && CONFIG_UART_IRQ_SAFE
	hal_irq_state_t key = hal_irq_save();
#endif

	while (*s != '\0') {
		if (*s == '\n') {
			__soc_uart_putc('\r');
		}
		__soc_uart_putc(*s++);
	}

#if defined(CONFIG_UART_IRQ_SAFE) && CONFIG_UART_IRQ_SAFE
	hal_irq_restore(key);
#endif
}

#endif /* MOD_MODULE_HAL_UART */

#endif /* HAL_UART_H */
