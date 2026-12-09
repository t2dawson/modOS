/*
 * Layer 2 Bare-Metal Boot Module (MOD_KERNEL=baremetal).
 *
 * Layer boundary: Depends on Layer 1 HAL (hal_cpu.h, hal_mem.h, hal_uart.h)
 * and Layer 2 internal contracts (boot.h, config_check.h).
 *
 * Provides a scheduler-free firmware runtime: Layer 0 runtime already ran .mod_init.*
 * driver hooks; this module initializes HAL UART/mem, calls weak main(), and
 * enters a low-power hal_cpu_idle() loop upon return.
 */
#include <stddef.h>

#include "hal/hal_cpu.h"
#include "hal/hal_mem.h"
#include "hal/hal_uart.h"
#include "kernel/internal/boot.h"
#include "kernel/internal/config_check.h"

/* Weak so loader-only or hook-driven firmware images can omit main(). */
extern int main(void) __attribute__((weak));

__attribute__((noreturn)) void os_boot_entry(const boot_args_t *args)
{
	(void)args;

	hal_uart_init();
	hal_mem_init();

	if (main != NULL) {
		(void)main();
	}

	for (;;) {
		hal_cpu_idle();
	}
}
