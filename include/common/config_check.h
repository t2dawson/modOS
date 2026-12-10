#ifndef COMMON_CONFIG_CHECK_H
#define COMMON_CONFIG_CHECK_H

#include "modos_autoconf.h"

/*
 * Layer-Agnostic Compile-Time Configuration & Capability Guards.
 *
 * Visibility: Staged into modos_inc/layer0..layer4 (depends ONLY on
 * modos_autoconf.h; zero layer dependencies).
 * Rejects mutually exclusive, unsupported, or misaligned build configurations
 * early in compilation rather than misconfiguring hardware at boot.
 */

#ifndef CONFIG_SYS_TICK_HZ
#define CONFIG_SYS_TICK_HZ 100
#endif

#ifndef CONFIG_MAX_TASKS
#define CONFIG_MAX_TASKS 8
#endif

#ifndef CONFIG_TASK_STACK_SIZE
#define CONFIG_TASK_STACK_SIZE 1024
#endif

#ifndef CONFIG_ENABLE_MPU
#define CONFIG_ENABLE_MPU 0
#endif

#ifndef CONFIG_ENABLE_MMU
#define CONFIG_ENABLE_MMU 0
#endif

#if defined(CONFIG_SYSCLK_HZ) && (CONFIG_SYSCLK_HZ == 0ULL)
#error "CONFIG_SYSCLK_HZ must be a positive clock frequency in Hz"
#endif

#if CONFIG_SYS_TICK_HZ <= 0
#error "CONFIG_SYS_TICK_HZ must be > 0"
#endif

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
    !(CONFIG_ENABLE_MPU || CONFIG_ENABLE_MMU || (defined(MOD_HAS_MM) && MOD_HAS_MM))
#error "CONFIG_USERSPACE=1 requires an active MM module or CONFIG_ENABLE_MPU/CONFIG_ENABLE_MMU"
#endif

#if CONFIG_MAX_TASKS < 2
#error "CONFIG_MAX_TASKS must be >= 2 (idle task plus at least one user task)"
#endif

#if defined(CONFIG_MAX_BUS_HANDLES) && (CONFIG_MAX_BUS_HANDLES < 1)
#error "CONFIG_MAX_BUS_HANDLES must be >= 1"
#endif

/* ARMv7-M MPU regions require power-of-2 sizes and matching natural alignment. */
#if (CONFIG_TASK_STACK_SIZE <= 0) || \
    ((CONFIG_TASK_STACK_SIZE & (CONFIG_TASK_STACK_SIZE - 1)) != 0)
#error "CONFIG_TASK_STACK_SIZE must be a positive power of 2"
#endif

#endif /* COMMON_CONFIG_CHECK_H */
