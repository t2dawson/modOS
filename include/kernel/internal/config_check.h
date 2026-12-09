#ifndef KERNEL_INTERNAL_CONFIG_CHECK_H
#define KERNEL_INTERNAL_CONFIG_CHECK_H

#include "modos_autoconf.h"
#include "kernel/internal/kernel_config.h"

/*
 * Compile-Time Configuration & Capability Guards.
 *
 * Visibility: Layer 2 Kernel-only (NEVER exposed to modos_app).
 * Rejects mutually exclusive, unsupported, or misaligned build configurations
 * early in compilation rather than misconfiguring hardware at boot.
 */

#if CONFIG_ENABLE_MPU && CONFIG_ENABLE_MMU
#error "CONFIG_ENABLE_MPU and CONFIG_ENABLE_MMU are mutually exclusive"
#endif

#if CONFIG_ENABLE_MPU && defined(ARCH_HAS_MPU) && !ARCH_HAS_MPU
#error "CONFIG_ENABLE_MPU=1 requires target architecture support (ARCH_HAS_MPU=1)"
#endif

#if CONFIG_ENABLE_MMU && defined(ARCH_HAS_MMU) && !ARCH_HAS_MMU
#error "CONFIG_ENABLE_MMU=1 requires target architecture support (ARCH_HAS_MMU=1)"
#endif

#if defined(CONFIG_USERSPACE) && CONFIG_USERSPACE && \
    !(CONFIG_ENABLE_MPU || CONFIG_ENABLE_MMU)
#error "CONFIG_USERSPACE=1 requires CONFIG_ENABLE_MPU=1 or CONFIG_ENABLE_MMU=1"
#endif

#if CONFIG_MAX_TASKS < 2
#error "CONFIG_MAX_TASKS must be >= 2 (idle task plus at least one user task)"
#endif

/* ARMv7-M MPU regions require power-of-2 sizes and matching natural alignment. */
#if (CONFIG_TASK_STACK_SIZE <= 0) || \
    ((CONFIG_TASK_STACK_SIZE & (CONFIG_TASK_STACK_SIZE - 1)) != 0)
#error "CONFIG_TASK_STACK_SIZE must be a positive power of 2"
#endif

#endif /* KERNEL_INTERNAL_CONFIG_CHECK_H */
