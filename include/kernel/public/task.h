#ifndef KERNEL_PUBLIC_TASK_H
#define KERNEL_PUBLIC_TASK_H

/*
 * Public Kernel API: Task Management.
 *
 * Visibility: Layer 3 Drivers and Layer 4 User Applications (modos_app).
 * Hides internal TCB layouts, stack storage, and HAL types from user code.
 */
typedef void (*os_task_fn_t)(void);

#ifdef __cplusplus
extern "C" {
#endif
/* Create a ready user task running `entry`; returns task ID (>= 1) or -1. */
int os_task_create(os_task_fn_t entry);

/*
 * Stage 2 placeholder: Cooperative yield API.
 * void os_task_yield(void);
 */

#ifdef __cplusplus
}
#endif
#endif /* KERNEL_PUBLIC_TASK_H */
