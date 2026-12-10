#ifndef SOC_LM3S6965_UART_H
#define SOC_LM3S6965_UART_H

/*
 * Capability: PROVIDES_EXCLUSIVE SOC
 *
 * Layer 0 SoC Serial Primitives: LM3S6965 UART0.
 *
 * Stateless, silicon-accurate MMIO primitives used by Layer 1 (hal/hal_uart.c).
 * Line-ending policy (\n -> \r\n) and IRQ serialization live in upper layers.
 */

#include <stdint.h>

#include "lm3s6965_regs.h"

static inline void __soc_uart_init(void)
{
	/* Hardware UART0 uses reset-default 8N1 TX state when enabled by reset/boot. */
}

static inline void __soc_uart_putc(char c)
{
	/*
	 * Poll UART Flag Register TXFF (bit 5) until the 16-byte hardware TX FIFO
	 * has room; prevents byte drops on real LM3S6965 silicon and works cleanly
	 * under QEMU's PL011-compatible LM3S6965 UART0 model.
	 */
	while ((UART0->FR & UART_FR_TXFF_Msk) != 0U) {
	}

	UART0->DR = (uint32_t)c;
}

#endif /* SOC_LM3S6965_UART_H */
