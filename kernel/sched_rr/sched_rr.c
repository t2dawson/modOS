/*
 * Layer 2 Round-Robin Preemptive Scheduler Module (sched_rr).
 *
 * Layer boundary: Uses only Layer 1 HAL (hal_cpu.h, hal_mem.h) and Layer 2
 * contracts (module_abi.h, sched.h, kernel/public/task.h). Registers
 * rr_sched_tick() as the runtime timer callback in hal_timer_init(), avoiding
 * hardcoded cross-layer ISR symbol references.
 *
 * Symbol binding: Uses MOD_FUNC_IMPL(contract_fn, impl_fn) to alias public
 * and internal scheduler contracts directly to internal rr_* functions with
 * compile-time signature checking and zero wrapper overhead even at -O0.
 */
#include <stddef.h>
#include <stdint.h>

#include "arch/module_abi.h"
#include "hal/hal_cpu.h"
#include "kernel/internal/config_check.h"
#include "kernel/internal/sched.h"
#include "kernel/public/task.h"

/* Global TCB pointers consumed by Layer 0 assembly context switch (sp at offset 0). */
tcb_t *volatile current_tcb;
tcb_t *volatile next_tcb;

static tcb_t tasks[CONFIG_MAX_TASKS];
static uint8_t idle_stack[CONFIG_IDLE_STACK_SIZE] __attribute__((aligned(8)));
static uint8_t task_stacks[CONFIG_MAX_TASKS - 1][CONFIG_TASK_STACK_SIZE]
__attribute__((aligned(CONFIG_TASK_STACK_SIZE)));

static void rr_sched_tick(void);

static void idle_task(void)
{
	for (;;) {
		hal_cpu_idle();
	}
}

static void task_exit(void)
{
	hal_irq_state_t state = hal_irq_save();

	current_tcb->state = TASK_BLOCKED;
	rr_sched_tick();
	hal_irq_restore(state);

	for (;;) {
		hal_cpu_idle();
	}
}

static tcb_t *select_next_task(void)
{
	uint8_t idx = current_tcb->id;

	/* Scan user task slots 1..CONFIG_MAX_TASKS-1 round-robin before falling back to idle (0). */
	for (uint32_t i = 1U; i < CONFIG_MAX_TASKS; ++i) {
		idx++;
		if (idx >= CONFIG_MAX_TASKS) {
			idx = 1U;
		}

		if (tasks[idx].state == TASK_READY) {
			return &tasks[idx];
		}
	}

	return &tasks[0];
}

static void rr_sched_init(void)
{
	tasks[0].mem.stack_base = (uintptr_t)idle_stack;
	tasks[0].mem.stack_size = sizeof(idle_stack);
	tasks[0].mem.page_table_root = 0U;
	tasks[0].sp = hal_stack_init(
		(uintptr_t *)(idle_stack + sizeof(idle_stack)), idle_task, task_exit);
	tasks[0].state = TASK_READY;
	tasks[0].wake_tick = 0U;
	tasks[0].sched_priv = 0U;
	tasks[0].id = 0U;

	current_tcb = &tasks[0];
	next_tcb = current_tcb;
}

static int rr_sched_create_task(hal_task_entry_t entry)
{
	if (entry == NULL) {
		return -1;
	}

	for (uint32_t i = 1U; i < CONFIG_MAX_TASKS; ++i) {
		if (tasks[i].state == TASK_UNUSED) {
			uint8_t *stack = task_stacks[i - 1U];

			tasks[i].mem.stack_base = (uintptr_t)stack;
			tasks[i].mem.stack_size = CONFIG_TASK_STACK_SIZE;
			tasks[i].mem.page_table_root = 0U;
			tasks[i].sp = hal_stack_init(
				(uintptr_t *)(stack + CONFIG_TASK_STACK_SIZE), entry, task_exit);
			tasks[i].state = TASK_READY;
			tasks[i].wake_tick = 0U;
			tasks[i].sched_priv = 0U;
			tasks[i].id = (uint8_t)i;

			return (int)i;
		}
	}

	return -1;
}

static void rr_sched_tick(void)
{
	next_tcb = select_next_task();
	if (next_tcb != current_tcb) {
		hal_mem_switch(&next_tcb->mem);
		hal_trigger_context_switch();
	}
}

static __attribute__((noreturn)) void rr_sched_start(uint32_t tick_hz)
{
	(void)hal_irq_save();
	current_tcb = select_next_task();
	next_tcb = current_tcb;

	hal_cpu_init();
	hal_mem_switch(&current_tcb->mem);
	/* Pass rr_sched_tick as a runtime callback; HAL/arch never hardcodes it. */
	hal_timer_init(tick_hz, rr_sched_tick);
	hal_start_first_task();
}

/* Zero-overhead contract symbol bindings (type-checked via __typeof__). */
MOD_FUNC_IMPL(sched_init, rr_sched_init);
MOD_FUNC_IMPL(sched_create_task, rr_sched_create_task);
MOD_FUNC_IMPL(os_task_create, rr_sched_create_task);
MOD_FUNC_IMPL(sched_tick, rr_sched_tick);
MOD_FUNC_IMPL(sched_start, rr_sched_start);
