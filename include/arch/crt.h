#ifndef ARCH_CRT_H
#define ARCH_CRT_H

#include <stdint.h>

/*
 * Layer 0 Startup-to-CRT Contract & Early Boot Register Forwarding.
 *
 * boot_args_t carries bootloader/firmware/hypervisor registers from
 * Reset_Handler -> crt0 -> os_boot_entry(args). Cortex-M3 passes NULL;
 * RISC-V, ARM64, and paravirtualized guest VMs populate DTB / hart / HV fields.
 */
typedef struct boot_args {
	uintptr_t dtb_addr;     /* Device tree blob address (0 if unused). */
	uintptr_t hart_id;      /* Boot CPU / hart identifier. */
	uintptr_t hv_info_addr; /* Hypervisor / bootloader info pointer (0 if unused). */
} boot_args_t;

__attribute__((noreturn)) void arch_c_runtime_init(const boot_args_t *args);

#endif /* ARCH_CRT_H */
