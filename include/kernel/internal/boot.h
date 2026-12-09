#ifndef KERNEL_INTERNAL_BOOT_H
#define KERNEL_INTERNAL_BOOT_H

#include "arch/runtime.h"

/*
 * Internal Kernel Contract: Layer 2 Boot Entry Point.
 *
 * Visibility: Layer 2 Kernel-only (NEVER exposed to modos_app).
 * Implemented by the active boot module (kernel/boot_rtos/ or
 * kernel/boot_baremetal/) and invoked by the Layer 0 runtime module after
 * .data/.bss setup and .mod_init.* constructor execution complete.
 */
__attribute__((noreturn)) void os_boot_entry(const boot_args_t *args);

#endif /* KERNEL_INTERNAL_BOOT_H */
