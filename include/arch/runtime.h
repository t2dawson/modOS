#ifndef ARCH_RUNTIME_H
#define ARCH_RUNTIME_H

#include <stdint.h>

/*
 * Layer 0 Startup-to-Runtime Contract & Canonical Linker Symbol Interface.
 *
 * Visibility: Layer 0 (arch/, soc/, boards/, runtime) and Layer 2 boot entry.
 *
 * Language-agnostic contract: the runtime module can be implemented in
 * Assembly, C, C++20, or #![no_std] Rust. All board linker scripts must export
 * the canonical section boundary symbols declared below so runtime modules
 * never scatter duplicate extern declarations across source files.
 */

/* Function pointer type stored in the sorted .mod_init.* linker section. */
typedef void (*runtime_init_fn_t)(void);

/* Canonical linker script symbols exported by boards/<board>/linker.ld. */
extern uint32_t _sidata; /* Flash/ROM load address (LMA) of .data section. */
extern uint32_t _sdata;  /* Start of initialized .data in SRAM (VMA). */
extern uint32_t _edata;  /* End of initialized .data in SRAM (VMA). */
extern uint32_t _sbss;   /* Start of zero-initialized .bss in SRAM. */
extern uint32_t _ebss;   /* End of zero-initialized .bss in SRAM. */
extern uint32_t _estack; /* Top of initial main stack (MSP) in SRAM. */

extern const runtime_init_fn_t __mod_init_start[]; /* First .mod_init.* entry. */
extern const runtime_init_fn_t __mod_init_end[];   /* Past-the-end .mod_init.* marker. */

/*
 * Architecture-neutral early boot arguments forwarded from Reset_Handler
 * through the runtime module into os_boot_entry(args). Cortex-M3 passes NULL;
 * RISC-V, ARM64, and guest VMs populate DTB / hart / hypervisor fields.
 */
typedef struct boot_args {
	uintptr_t dtb_addr;     /* Device tree blob address (0 if unused). */
	uintptr_t hart_id;      /* Boot CPU / hart identifier. */
	uintptr_t hv_info_addr; /* Hypervisor / bootloader info pointer (0 if unused). */
} boot_args_t;

/* Implemented by the Layer 0 runtime module (e.g., arch/common/runtime.c). */
__attribute__((noreturn)) void arch_runtime_init(const boot_args_t *args);

#endif /* ARCH_RUNTIME_H */
