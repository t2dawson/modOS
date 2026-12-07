#ifndef HAL_CPU_H
#define HAL_CPU_H

#include <stdint.h>

/*
 * Layer 1 Hardware Abstraction Contract: CPU, Timers, and Context Switching.
 *
 * Visibility: Layer 1 (hal/) and Layer 2 (kernel/) ONLY. Layer 4 applications
 * must never include this header directly.
 *
 * Design choice: Interrupt-driven callbacks (hal_timer_cb_t) are registered at
 * runtime rather than hardcoded as cross-layer ISR symbol names, keeping HAL
 * and architecture layers decoupled from any specific scheduler or kernel mode.
 */

/* Matches native CPU status register width (32-bit on ARMv7-M, 64-bit on RV64). */
typedef uintptr_t hal_irq_state_t;
typedef void (*hal_task_entry_t)(void);
typedef void (*hal_timer_cb_t)(void);

/* Core CPU setup and low-power idle. */
void hal_cpu_init(void);
void hal_cpu_idle(void);

/* Preemptive tick timer (invoking on_tick from timer IRQ) and context switch. */
void hal_timer_init(uint32_t tick_hz, hal_timer_cb_t on_tick);
void hal_trigger_context_switch(void);

/* Critical section interrupt masking. */
hal_irq_state_t hal_irq_save(void);
void hal_irq_restore(hal_irq_state_t state);

/* Task stack frame initialization and scheduler launch. */
uintptr_t *hal_stack_init(uintptr_t *stack_top, hal_task_entry_t entry,
                          hal_task_entry_t exit_handler);
__attribute__((noreturn)) void hal_start_first_task(void);

#endif /* HAL_CPU_H */
