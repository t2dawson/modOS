#ifndef HAL_CPU_H
#define HAL_CPU_H

/*
 * Capability: PROVIDES_EXCLUSIVE HAL_CPU
 *
 * Layer 1 Hardware Abstraction Contract: Core CPU, IRQs, & Context Bridge.
 *
 * Visibility: Layer 1 (hal/), Layer 2 (kernel/), and Layer 3 (drivers/).
 * Layer 4 applications must never include this header directly.
 *
 * Adjacent-layer bridging:
 *   - Layer 2 (kernel/time, kernel/sched_*) implements hal_on_tick() and
 *     hal_on_reschedule() inside its own .c file via MOD_FUNC_IMPL(...) without
 *     ever including Layer 0 arch/irq.h.
 *   - When MOD_HAS_HAL_CPU == 1, hal/cpu/hal_cpu.c bridges Layer 0
 *     __arch_on_tick() / __arch_on_reschedule() to hal_on_tick() /
 *     hal_on_reschedule().
 *   - When MOD_HAS_HAL_CPU == 0 (MOD_HAL=none), static inline pass-throughs
 *     forward hal_* calls directly to Layer 0 __arch_* primitives, and the
 *     active Layer 2 .c module binds __arch_on_* directly (never inside a
 *     multi-included header).
 */

#include <stdint.h>

#include "hal/hal_timer.h"
#include "modos_autoconf.h"

#if defined(MOD_HAS_HAL_CPU) && MOD_HAS_HAL_CPU

#ifdef __cplusplus
extern "C" {
#endif

/* Matches native CPU status register width (32-bit on ARMv7-M, 64-bit on RV64). */
typedef uintptr_t hal_irq_state_t;
typedef void (*hal_task_entry_t)(void);

/* Layer 1 -> Layer 2 callback contracts bridged from Layer 0 traps/IRQs. */
void hal_on_tick(void);
void hal_on_reschedule(void);

/* Core CPU setup and low-power idle. */
void hal_cpu_init(void);
void hal_cpu_idle(void);

/* Deferred context-switch / reschedule request. */
void hal_trigger_reschedule(void);
void hal_trigger_context_switch(void);

/* Critical section interrupt masking. */
hal_irq_state_t hal_irq_save(void);
void hal_irq_restore(hal_irq_state_t state);

/* Task stack frame initialization and scheduler launch. */
uintptr_t *hal_stack_init(uintptr_t *stack_top, hal_task_entry_t entry,
                          hal_task_entry_t exit_handler);
__attribute__((noreturn)) void hal_start_first_task(void);

#ifdef __cplusplus
}
#endif

#else /* Granular pass-through: HAL_CPU omitted -> inline to Layer 0 __arch_*. */

#include "_passthru/arch/arch_cpu.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef uintptr_t hal_irq_state_t;
typedef void (*hal_task_entry_t)(void);

void hal_on_tick(void);
void hal_on_reschedule(void);

static inline void hal_cpu_init(void)
{
	__arch_cpu_init();
}

static inline void hal_cpu_idle(void)
{
	__arch_wfi();
}

static inline void hal_trigger_reschedule(void)
{
	__arch_trigger_reschedule();
}

static inline void hal_trigger_context_switch(void)
{
	__arch_trigger_reschedule();
}

static inline hal_irq_state_t hal_irq_save(void)
{
	return (hal_irq_state_t)__arch_irq_save();
}

static inline void hal_irq_restore(hal_irq_state_t state)
{
	__arch_irq_restore((uintptr_t)state);
}

static inline uintptr_t *hal_stack_init(uintptr_t *stack_top,
                                        hal_task_entry_t entry,
                                        hal_task_entry_t exit_handler)
{
	return __arch_stack_init(stack_top, entry, exit_handler);
}

static inline __attribute__((noreturn)) void hal_start_first_task(void)
{
	__arch_start_first_task();
}

#ifdef __cplusplus
}
#endif

#endif /* MOD_HAS_HAL_CPU */

#endif /* HAL_CPU_H */
