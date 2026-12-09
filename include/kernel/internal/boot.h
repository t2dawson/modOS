#ifndef KERNEL_INTERNAL_BOOT_H
#define KERNEL_INTERNAL_BOOT_H

#include "arch/crt.h"

/*
 * Internal Kernel Contract: Layer 2 Boot Entry Point.
 *
 * Visibility: Layer 2 Kernel-only (NEVER exposed to modos_app).
 * Implemented by the active boot module (kernel/boot/boot_rtos.c or
 * kernel/boot/boot_baremetal.c) and invoked by crt0 after .data/.bss setup
 * and .mod_init.* constructor execution complete.
 */
__attribute__((noreturn)) void os_boot_entry(const boot_args_t *args);

#endif /* KERNEL_INTERNAL_BOOT_H */
