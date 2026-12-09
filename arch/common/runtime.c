/*
 * Layer 0 Shared Runtime Initialization (runtime).
 *
 * Layer boundary: Uses only Layer 0 contracts (include/arch/runtime.h), which
 * centralize the canonical linker script symbols (_sidata, _sdata, _edata,
 * _sbss, _ebss, __mod_init_start, __mod_init_end). Never includes hal/,
 * kernel/, drivers/, or examples/.
 *
 * Startup sequence:
 *   1. Copy initialized .data from Flash (_sidata) into SRAM (_sdata.._edata).
 *   2. Zero-initialize .bss and COMMON storage (_sbss.._ebss).
 *   3. Iterate prioritized .mod_init.* constructors (__mod_init_start.._end)
 *      so static drivers self-register even when MOD_KERNEL == "none".
 *   4. Hand off boot_args_t to weak os_boot_entry(args) when a kernel boot
 *      module is linked, or invoke weak main() directly in MOD_KERNEL="none".
 */
#include <stddef.h>
#include <stdint.h>

#include "arch/runtime.h"

/* Weak Layer 2 boot entry (present in rtos/baremetal; NULL in MOD_KERNEL=none). */
extern void os_boot_entry(const boot_args_t *args) __attribute__((weak));

/* Weak Layer 4 application entry (invoked directly when os_boot_entry is NULL). */
extern int main(void) __attribute__((weak));

__attribute__((noreturn)) void arch_runtime_init(const boot_args_t *args)
{
	/* Copy initialized data from its Flash load address (_sidata) into SRAM. */
	uint32_t *source = &_sidata;
	uint32_t *destination;

	for (destination = &_sdata; destination < &_edata; ++destination) {
		*destination = *source++;
	}

	/* Zero-initialize .bss and COMMON globals in SRAM. */
	for (destination = &_sbss; destination < &_ebss; ++destination) {
		*destination = 0U;
	}

	/* Execute prioritized .mod_init.* hooks (.mod_init.1 -> .2 -> .3 -> .4). */
	for (const runtime_init_fn_t *fn = __mod_init_start; fn < __mod_init_end; ++fn) {
		if (*fn != NULL) {
			(*fn)();
		}
	}

	/* Enter Layer 2 kernel boot if linked; otherwise run bare main() directly. */
	if (os_boot_entry != NULL) {
		os_boot_entry(args);
	} else if (main != NULL) {
		(void)main();
	}

	for (;;) {
	}
}
