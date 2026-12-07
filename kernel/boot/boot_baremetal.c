/*
 * Layer 2 Bare-Metal Boot Module (MOD_KERNEL=none).
 *
 * Layer boundary: Depends on Layer 1 HAL (hal_cpu.h, hal_mem.h, hal_uart.h)
 * and Layer 2 internal contracts (boot.h, config_check.h, module.h).
 *
 * Provides a zero-scheduler firmware runtime: initializes early UART and
 * memory protection, runs prioritized .mod_init hooks so Layer 3 drivers still
 * auto-register, calls main(), and idles in low-power wait if main() returns.
 */
#include <stddef.h>

#include "hal/hal_cpu.h"
#include "hal/hal_mem.h"
#include "hal/hal_uart.h"
#include "kernel/internal/boot.h"
#include "kernel/internal/config_check.h"
#include "kernel/internal/module.h"

extern const mod_init_fn_t __mod_init_start[];
extern const mod_init_fn_t __mod_init_end[];

/* Weak so loader-only or hook-driven firmware images can omit main(). */
extern int main(void) __attribute__((weak));

static void run_mod_init_hooks(void)
{
	for (const mod_init_fn_t *fn = __mod_init_start; fn < __mod_init_end; ++fn) {
		if (*fn != NULL) {
			(*fn)();
		}
	}
}

__attribute__((noreturn)) void kernel_boot(void)
{
	hal_uart_init();
	hal_mem_init();

	/* Auto-register drivers and subsystems before entering bare-metal main(). */
	run_mod_init_hooks();

	if (main != NULL) {
		(void)main();
	}

	for (;;) {
		hal_cpu_idle();
	}
}
