/*
 * Layer 4 Bare-Metal / Raw Example: Single-Entry UART Output.
 *
 * Layer boundary: Includes ONLY the public console contract (kernel/public/io.h).
 * Reports the active execution tier clearly via auto-generated modos_autoconf.h:
 *   - MOD_KERNEL=baremetal: runs under kernel/boot_baremetal/ -> hal_cpu_idle().
 *   - MOD_KERNEL=none:      runs directly from Layer 0 runtime with zero kernel/HAL modules.
 */
#include "kernel/public/io.h"

int main(void)
{
#if defined(MOD_KERNEL_BAREMETAL)
	os_puts("modOS baremetal OS mode (MOD_KERNEL=baremetal) running!\n");
#elif defined(MOD_KERNEL_NONE)
	os_puts("modOS raw metal mode (MOD_KERNEL=none) running!\n");
#else
	os_puts("modOS kernel mode running!\n");
#endif
	return 0;
}
