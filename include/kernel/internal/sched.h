#ifndef KERNEL_INTERNAL_SCHED_H
#define KERNEL_INTERNAL_SCHED_H

#include <stdint.h>

#include "hal/hal_cpu.h"
#include "hal/hal_mem.h"
#include "kernel/internal/kernel_config.h"

/*
 * Internal Kernel Contract: Scheduler & Task Control Block.
 *
 * Visibility: Layer 2 Kernel-only (NEVER exposed to modos_app).
 *
 * Invariant: `sp` MUST remain at offset 0 of `tcb_t` because architecture
 * assembly context-switch handlers (e.g., PendSV_Handler) load and store the
 * task stack pointer directly via `[tcb_ptr]`.
 */
typedef enum {
	TASK_UNUSED = 0,
	TASK_READY,
	TASK_BLOCKED
} task_state_t;

typedef struct {
	uintptr_t *sp;       /* Offset 0: saved stack pointer for context switch. */
	uint8_t id;          /* Task slot index (0 = idle, 1..N = user tasks). */
	mem_domain_t mem;    /* Architecture-neutral memory protection descriptor. */
	task_state_t state;  /* Current lifecycle state. */
	uint32_t wake_tick;  /* Target tick for Stage 2 timed sleep. */
} tcb_t;

void sched_init(void);
int sched_create_task(hal_task_entry_t entry);
void sched_tick(void);
__attribute__((noreturn)) void sched_start(uint32_t tick_hz);

#endif /* KERNEL_INTERNAL_SCHED_H */
