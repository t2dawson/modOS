/*
 * Layer 0 Shared C Runtime Initialization (crt0).
 *
 * Layer boundary: Uses only Layer 0 contracts (include/arch/crt.h) and linker
 * section symbols. Never includes hal/, kernel/, drivers/, or examples/.
 *
 * Startup sequence:
 *   1. Copy initialized .data from Flash (_etext) into SRAM (_sdata.._edata).
 *   2. Zero-initialize .bss and COMMON storage (_sbss.._ebss).
 *   3. Iterate prioritized .mod_init.* constructors (__mod_init_start.._end)
 *      so static drivers self-register even when MOD_KERNEL == "none".
 *   4. Hand off boot_args_t to weak os_boot_entry(args) when a kernel boot
 *      module is linked, or invoke weak main() directly in MOD_KERNEL="none".
 */
#include <stddef.h>
#include <stdint.h>

#include "arch/crt.h"

typedef void (*crt_init_fn_t)(void);

extern uint32_t _etext, _sdata, _edata, _sbss, _ebss;
extern const crt_init_fn_t __mod_init_start[];
extern const crt_init_fn_t __mod_init_end[];

/* Weak Layer 2 boot entry (present in rtos/baremetal; NULL in MOD_KERNEL=none). */
extern void os_boot_entry(const boot_args_t *args) __attribute__((weak));

/* Weak Layer 4 application entry (invoked directly when os_boot_entry is NULL). */
extern int main(void) __attribute__((weak));

__attribute__((noreturn)) void arch_c_runtime_init(const boot_args_t *args)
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

	/* Execute prioritized .mod_init.* hooks (.mod_init.1 -> .2 -> .3 -> .4). */
	for (const crt_init_fn_t *fn = __mod_init_start; fn < __mod_init_end; ++fn) {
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
