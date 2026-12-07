/*
 * Layer 0 Shared C Runtime Initialization (crt0).
 *
 * Layer boundary: Uses only Layer 0 contracts (include/arch/crt.h) and linker
 * section symbols. Never includes hal/, kernel/, drivers/, or examples/.
 * After copying .data and zeroing .bss, transfers control to kernel_boot().
 */
#include <stdint.h>

#include "arch/crt.h"

extern uint32_t _etext, _sdata, _edata, _sbss, _ebss;

/* Contract provided by the active Layer 2 boot module (rtos or baremetal). */
extern __attribute__((noreturn)) void kernel_boot(void);

__attribute__((noreturn)) void arch_c_runtime_init(void)
{
	/* Copy initialized data from its Flash load address into SRAM. */
	uint32_t *source = &_etext;
	uint32_t *destination;

	for (destination = &_sdata; destination < &_edata; ++destination) {
		*destination = *source++;
	}

	/* Zero-initialize .bss and COMMON globals in SRAM. */
	for (destination = &_sbss; destination < &_ebss; ++destination) {
		*destination = 0U;
	}

	/* C runtime is ready; enter the configured Layer 2 boot module. */
	kernel_boot();
}
