#ifndef HAL_CPU_H
#define HAL_CPU_H

#include <stdint.h>

#include "modos_autoconf.h"

/*
 * Layer 1 Hardware Abstraction Contract: CPU, Timers, and Context Switching.
 *
 * Visibility: Layer 1 (hal/), Layer 2 (kernel/), and Layer 3 (drivers/).
 * Layer 4 applications must never include this header directly.
 *
 * Granular removability:
 *   - When MOD_MODULE_HAL_CPU (or MOD_MODULE_HAL) is enabled, emits normal
 *     extern declarations backed by hal/hal_cpu.c.
 *   - When omitted, provides zero-overhead static inline pass-throughs
 *     directly to Layer 0 __arch_* primitives via the staged _passthru/ tree.
 */

/* Matches native CPU status register width (32-bit on ARMv7-M, 64-bit on RV64). */
typedef uintptr_t hal_irq_state_t;
typedef void (*hal_task_entry_t)(void);
typedef void (*hal_timer_cb_t)(void);

#if defined(MOD_MODULE_HAL_CPU) || defined(MOD_MODULE_HAL)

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

#else /* Granular pass-through: hal_cpu omitted -> inline to Layer 0 __arch_*. */

#include "_passthru/arch/arch_cpu.h"
#include "_passthru/board/board_config.h"

static inline void hal_cpu_init(void)
{
	__arch_cpu_init();
}

static inline void hal_cpu_idle(void)
{
	__arch_wfi();
}

static inline void hal_timer_init(uint32_t tick_hz, hal_timer_cb_t on_tick)
{
	if (tick_hz == 0U) {
		return;
	}

	uint32_t cycles = BOARD_SYSCLK_HZ / tick_hz;
	uint32_t reload = (cycles == 0U) ? 0U : cycles - 1U;
	if (reload > ARCH_TIMER_MAX_RELOAD) {
		reload = ARCH_TIMER_MAX_RELOAD;
	}

	__arch_timer_start(reload, on_tick);
}

static inline void hal_trigger_context_switch(void)
{
	__arch_trigger_context_switch();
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

#endif /* MOD_MODULE_HAL_CPU */

#endif /* HAL_CPU_H */
