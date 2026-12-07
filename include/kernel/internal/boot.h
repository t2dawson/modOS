#ifndef KERNEL_INTERNAL_BOOT_H
#define KERNEL_INTERNAL_BOOT_H

/*
 * Internal Kernel Contract: Boot Entry Point.
 *
 * Visibility: Layer 2 Kernel-only (NEVER exposed to modos_app).
 * Implemented by the active boot module (e.g., kernel/boot.c for RTOS mode
 * or kernel/boot_baremetal.c for bare-metal mode) and invoked by crt0 after
 * .data/.bss initialization completes.
 */
__attribute__((noreturn)) void kernel_boot(void);

#endif /* KERNEL_INTERNAL_BOOT_H */
