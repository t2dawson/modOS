/*
 * Layer 2 RTOS Boot Module (MOD_KERNEL=rtos).
 *
 * Layer boundary: Depends on Layer 1 HAL (hal_uart.h, hal_mem.h) and Layer 2
 * internal kernel contracts (config_check.h, boot.h, sched.h).
 *
 * Boot sequence (Layer 0 runtime already copied .data/.bss and executed .mod_init.*):
 *   1. Initialize early-boot polled UART, memory protection, and scheduler.
 *   2. Invoke weak application main() if linked (optional if loader enabled).
 *   3. Start preemptive tick timer and launch the first ready task.
 */
#include <stddef.h>

#include "hal/hal_mem.h"
#include "hal/hal_uart.h"
#include "kernel/internal/boot.h"
#include "kernel/internal/config_check.h"
#include "kernel/internal/sched.h"

/* Weak so loader-only builds (CONFIG_ENABLE_LOADER=1, no static app) link cleanly. */
extern int main(void) __attribute__((weak));

__attribute__((noreturn)) void os_boot_entry(const boot_args_t *args)
{
	(void)args;

	hal_uart_init();
	hal_mem_init();
	sched_init();

	if (main != NULL) {
		(void)main();
	}

	sched_start(CONFIG_TICK_HZ);
}
