#ifndef KERNEL_PUBLIC_TASK_H
#define KERNEL_PUBLIC_TASK_H

/*
 * Capability: PROVIDES_EXCLUSIVE SCHED
 *
 * Public Kernel API: Task Management & Cooperative Yield.
 *
 * Visibility: Layer 2 (kernel/), Layer 3 (drivers/), and Layer 4 (apps/).
 * Hides internal TCB layouts, stack storage, and HAL types from user code.
 *
 * Capability-gated removability: when no module providing SCHED is active
 * (MOD_HAS_SCHED == 0), os_task_create() and os_task_yield() collapse to
 * zero-overhead static inline stubs.
 */

#include "modos_autoconf.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*os_task_fn_t)(void);

#if defined(MOD_HAS_SCHED) && MOD_HAS_SCHED

/* Create a ready user task running `entry`; returns task ID (>= 1) or -1. */
int os_task_create(os_task_fn_t entry);

/* Voluntarily yield the remainder of the current task's time slice. */
void os_task_yield(void);

#else

static inline int os_task_create(os_task_fn_t entry)
{
	(void)entry;
	return -1;
}

static inline void os_task_yield(void)
{
}

#endif /* MOD_HAS_SCHED */

#ifdef __cplusplus
}
#endif

#endif /* KERNEL_PUBLIC_TASK_H */
