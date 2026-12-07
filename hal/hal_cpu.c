/*
 * Layer 1 HAL CPU Implementation.
 *
 * Layer boundary: Depends ONLY on Layer 0 (board_config.h, arch_cpu.h) and
 * Layer 1 contracts (include/hal/hal_cpu.h). ZERO includes from kernel/.
 *
 * Timer tick routing: hal_timer_init() forwards the caller's callback to
 * __arch_timer_start(), decoupling Layer 1 from Layer 2 scheduler symbols.
 */
#include <stdint.h>

#include "arch_cpu.h"
#include "board_config.h"
#include "hal/hal_cpu.h"

void hal_cpu_init(void)
{
	__arch_cpu_init();
}

void hal_cpu_idle(void)
{
	__arch_wfi();
}

void hal_timer_init(uint32_t tick_hz, hal_timer_cb_t on_tick)
{
	if (tick_hz == 0U) {
		return;
	}

	/* Convert board clock and requested tick rate into 24-bit reload ticks. */
	uint32_t cycles = BOARD_SYSCLK_HZ / tick_hz;
	uint32_t reload = (cycles == 0U) ? 0U : cycles - 1U;
	if (reload > ARCH_TIMER_MAX_RELOAD) {
		reload = ARCH_TIMER_MAX_RELOAD;
	}

	__arch_timer_start(reload, on_tick);
}

void hal_trigger_context_switch(void)
{
	__arch_trigger_context_switch();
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
