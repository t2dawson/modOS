#ifndef HAL_UART_H
#define HAL_UART_H

/*
 * Layer 1 Hardware Abstraction Contract: Early-Boot / Panic Polled Serial.
 *
 * Visibility: Layer 1 (hal/) and Layer 2 (kernel/) ONLY.
 *
 * Provides minimal polled serial I/O available before Layer 3 drivers register
 * and as a fallback if no "uart0" device is registered.
 */
void hal_uart_init(void);
void hal_uart_putc(char c);
void hal_uart_puts(const char *s);

#endif /* HAL_UART_H */
