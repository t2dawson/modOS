/*
 * Layer 0 Vector Table & Core Exception Dispatch (ARM Cortex-M3).
 *
 * Layer boundary: Includes only Layer 0 headers (include/arch/crt.h,
 * include/arch/irq.h, and arch_cpu.h). Routes SysTick, PendSV (fallback), and
 * SVC through runtime callbacks and standardized weak arch-to-kernel hooks
 * without ever hardcoding Layer 2 scheduler or syscall symbols.
 */
#include <stddef.h>
#include <stdint.h>

#include "arch/crt.h"
#include "arch/irq.h"
#include "arch_cpu.h"

extern uint32_t _estack;

void Default_Handler(void);
__attribute__((noreturn)) void Reset_Handler(void);
void SVC_Handler(void);
void SysTick_Handler(void);

/*
 * Default empty weak arch-to-kernel hooks; Layer 2 modules may override any
 * hook strongly without modifying Layer 0 vector code.
 */
__attribute__((weak)) void __arch_on_tick(void)
{
}

__attribute__((weak)) void __arch_on_reschedule(void)
{
}

__attribute__((weak)) void __arch_on_syscall(void)
{
}

/*
 * Weak PendSV_Handler and __arch_start_first_task fallbacks allow baremetal
 * and raw builds to omit context.s cleanly; in MOD_KERNEL=rtos, strong symbols
 * in arch/arm-cm3/context.s override both.
 */
__attribute__((weak)) void PendSV_Handler(void)
{
	__arch_on_reschedule();
}

__attribute__((weak, noreturn)) void __arch_start_first_task(void)
{
	for (;;) {
	}
}

/* Runtime timer callback pointer shared with arch_cpu.h primitives. */
void (*s_timer_cb)(void) = NULL;

/* Placed at 0x00000000 in Flash via .isr_vector; indices match ARMv7-M vectors. */
__attribute__((section(".isr_vector"), used))
const uintptr_t vector_table[] = {
	(uintptr_t)&_estack,        /* 0: Initial Main Stack Pointer (MSP). */
	(uintptr_t)Reset_Handler,   /* 1: Reset -> forwards boot_args_t to crt0. */
	(uintptr_t)Default_Handler, /* 2: NMI. */
	(uintptr_t)Default_Handler, /* 3: HardFault. */
	(uintptr_t)Default_Handler, /* 4: MemManage. */
	(uintptr_t)Default_Handler, /* 5: BusFault. */
	(uintptr_t)Default_Handler, /* 6: UsageFault. */
	(uintptr_t)Default_Handler, /* 7: Reserved. */
	(uintptr_t)Default_Handler, /* 8: Reserved. */
	(uintptr_t)Default_Handler, /* 9: Reserved. */
	(uintptr_t)Default_Handler, /* 10: Reserved. */
	(uintptr_t)SVC_Handler,     /* 11: SVCall -> __arch_on_syscall(). */
	(uintptr_t)Default_Handler, /* 12: DebugMonitor. */
	(uintptr_t)Default_Handler, /* 13: Reserved. */
	(uintptr_t)PendSV_Handler,  /* 14: PendSV context switch / __arch_on_reschedule(). */
	(uintptr_t)SysTick_Handler, /* 15: SysTick timer IRQ. */
};

__attribute__((noreturn)) void Reset_Handler(void)
{
	/* Cortex-M3 has no firmware DTB/hypervisor boot args; pass NULL to crt0. */
	arch_c_runtime_init(NULL);
}

void SVC_Handler(void)
{
	__arch_on_syscall();
}

void SysTick_Handler(void)
{
	/* Dispatch runtime timer callback (if registered) and weak tick hook. */
	__arch_handle_timer_irq();
	__arch_on_tick();
}

void Default_Handler(void)
{
	/* Halt on unexpected faults rather than returning to corrupted state. */
	for (;;) {
	}
}
