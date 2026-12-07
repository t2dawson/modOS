/*
 * Layer 0 Context Switch & First-Task Launch (ARM Cortex-M3 / ARMv7-M).
 *
 * Stack model:
 *   - MSP (Main Stack Pointer): used exclusively by exception/IRQ handlers.
 *   - PSP (Process Stack Pointer): used by Thread mode tasks (CONTROL.SPSEL=1).
 *
 * TCB invariant:
 *   - `current_tcb` and `next_tcb` point to structures whose first word
 *     (offset 0) is the saved task PSP (`tcb_t.sp`).
 *   - Declared `.weak` so bare-metal builds (MOD_KERNEL=none, without a
 *     scheduler) link cleanly without pulling in RTOS scheduler symbols.
 */
.syntax unified
.cpu cortex-m3
.thumb

.weak current_tcb
.weak next_tcb

.global PendSV_Handler
.type PendSV_Handler, %function
.thumb_func
PendSV_Handler:
	/* Disable IRQs across TCB pointer swap; hardware already saved R0-R3, R12, LR, PC, xPSR on PSP. */
	cpsid i
	mrs r0, psp
	/* Push callee-saved R4-R11 onto the outgoing task's process stack. */
	stmdb r0!, {r4-r11}

	/* Save updated SP into current_tcb->sp (offset 0). */
	ldr r1, =current_tcb
	ldr r2, [r1]
	str r0, [r2]

	/* Advance current_tcb = next_tcb and load incoming task's saved SP. */
	ldr r3, =next_tcb
	ldr r2, [r3]
	str r2, [r1]
	ldr r0, [r2]

	/* Pop incoming R4-R11; R0 now points to the incoming hardware exception frame. */
	ldmia r0!, {r4-r11}
	msr psp, r0
	cpsie i

	/*
	 * EXC_RETURN = 0xFFFFFFFD: return to Thread mode, use PSP for unstacking
	 * R0-R3, R12, LR, PC, xPSR, and resume execution on PSP.
	 */
	ldr lr, =0xFFFFFFFD
	bx lr
.size PendSV_Handler, .-PendSV_Handler

.global __arch_start_first_task
.type __arch_start_first_task, %function
.thumb_func
__arch_start_first_task:
	/* Load initial task's SP from current_tcb->sp (offset 0). */
	ldr r0, =current_tcb
	ldr r0, [r0]
	ldr r0, [r0]

	/* Pop software-saved R4-R11 initialized by __arch_stack_init. */
	ldmia r0!, {r4-r11}

	/* Reserve R1 at base of the 32-byte hardware frame; set PSP past it. */
	mov r1, r0
	adds r0, r0, #32
	msr psp, r0

	/* Set CONTROL.SPSEL (bit 1) = 1 to switch Thread mode to PSP; ISB syncs pipeline. */
	mov r0, #2
	msr control, r0
	isb

	/* Manually load initial R0-R3, R12, LR, PC from frame (since we are not in an IRQ). */
	ldr r2, [r1, #24]
	ldr r0, [r1, #0]
	ldr r3, [r1, #12]
	ldr r12, [r1, #16]
	ldr lr, [r1, #20]
	ldr r1, [r1, #4]
	cpsie i
	bx r2
.size __arch_start_first_task, .-__arch_start_first_task
