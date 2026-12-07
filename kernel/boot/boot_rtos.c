/*
 * Layer 2 RTOS Boot Module (MOD_KERNEL=rtos).
 *
 * Layer boundary: Depends on Layer 1 HAL (hal_uart.h, hal_mem.h) and Layer 2
 * internal kernel contracts (config_check.h, boot.h, module.h, sched.h).
 *
 * Boot sequence:
 *   1. Initialize early-boot polled UART and memory protection hardware.
 *   2. Initialize scheduler data structures and idle task.
 *   3. Execute prioritized .mod_init callbacks (.mod_init.1 -> .2 -> .3).
 *   4. Invoke weak application main() if linked (optional if loader enabled).
 *   5. Start preemptive tick timer and launch the first ready task.
 */
#include <stddef.h>

#include "hal/hal_mem.h"
#include "hal/hal_uart.h"
#include "kernel/internal/boot.h"
#include "kernel/internal/config_check.h"
#include "kernel/internal/module.h"
#include "kernel/internal/sched.h"

extern const mod_init_fn_t __mod_init_start[];
extern const mod_init_fn_t __mod_init_end[];

/* Weak so loader-only builds (CONFIG_ENABLE_LOADER=1, no MOD_APP_DIR) link cleanly. */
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
	sched_init();

	/* Run auto-registered modules (early, drivers, subsystems) in linker order. */
	run_mod_init_hooks();

	if (main != NULL) {
		(void)main();
	}

	sched_start(CONFIG_TICK_HZ);
}
