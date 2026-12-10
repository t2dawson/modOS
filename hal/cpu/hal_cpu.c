/*
 * Capability: PROVIDES_EXCLUSIVE HAL_CPU
 *
 * Layer 1 Core CPU HAL Implementation.
 *
 * Layer boundary: Depends ONLY on Layer 0 (arch/irq.h, arch_cpu.h) and Layer 1
 * contracts (include/hal/hal_cpu.h). ZERO includes from kernel/, drivers/, or
 * examples/.
 *
 * Bridges Layer 0 weak traps (__arch_on_tick, __arch_on_reschedule) upward to
 * Layer 1 callbacks (hal_on_tick, hal_on_reschedule) so Layer 2 modules never
 * include arch/irq.h directly. Timer configuration lives in include/hal/hal_timer.h.
 */
#include <stdint.h>

#include "arch/irq.h"
#include "arch_cpu.h"
#include "hal/hal_cpu.h"

/* Weak defaults overridden strongly by kernel/time and kernel/sched_*. */
__attribute__((weak)) void hal_on_tick(void)
{
}

__attribute__((weak)) void hal_on_reschedule(void)
{
}

/* Bridge Layer 0 exception hooks cleanly into Layer 1 HAL callbacks. */
void __arch_on_tick(void)
{
	hal_on_tick();
}

void __arch_on_reschedule(void)
{
	hal_on_reschedule();
}

void hal_cpu_init(void)
{
	__arch_cpu_init();
}

void hal_cpu_idle(void)
{
	__arch_wfi();
}

void hal_trigger_reschedule(void)
{
	__arch_trigger_reschedule();
}

void hal_trigger_context_switch(void)
{
	__arch_trigger_reschedule();
}

hal_irq_state_t hal_irq_save(void)
{
	return (hal_irq_state_t)__arch_irq_save();
}

void hal_irq_restore(hal_irq_state_t state)
{
	__arch_irq_restore((uintptr_t)state);
}

uintptr_t *hal_stack_init(uintptr_t *stack_top, hal_task_entry_t entry,
                          hal_task_entry_t exit_handler)
{
	return __arch_stack_init(stack_top, entry, exit_handler);
}

__attribute__((noreturn)) void hal_start_first_task(void)
{
	__arch_start_first_task();
}
