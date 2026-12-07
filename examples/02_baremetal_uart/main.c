/*
 * Layer 4 Bare-Metal Example: Single-Entry UART Output (MOD_KERNEL=none).
 *
 * Layer boundary: Includes ONLY the public console contract (kernel/public/io.h).
 * When built with -DMOD_KERNEL=none, kernel/boot/boot_baremetal.c initializes
 * early UART/HAL and .mod_init drivers, invokes main(), and enters an idle
 * hal_cpu_idle() wait loop upon return.
 */
#include "kernel/public/io.h"

int main(void)
{
	os_puts("modOS bare-metal mode (MOD_KERNEL=none) running!\n");
	return 0;
}
