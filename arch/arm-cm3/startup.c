/*
 * Layer 0 Vector Table & Core Exception Dispatch (ARM Cortex-M3).
 *
 * Layer boundary: Includes only Layer 0 headers (include/arch/crt.h and
 * arch_cpu.h). SysTick_Handler invokes the runtime callback registered via
 * __arch_timer_start() rather than referencing any Layer 2 kernel symbol.
 */
#include <stddef.h>
#include <stdint.h>

#include "arch/crt.h"
#include "arch_cpu.h"

extern uint32_t _estack;
extern void PendSV_Handler(void);
void Default_Handler(void);
void SysTick_Handler(void);

/* Runtime timer callback pointer shared with arch_cpu.h primitives. */
void (*s_timer_cb)(void) = NULL;

/* Placed at 0x00000000 in Flash via .isr_vector; indices match ARMv7-M vectors. */
__attribute__((section(".isr_vector"), used))
const uintptr_t vector_table[] = {
	(uintptr_t)&_estack,             /* 0: Initial Main Stack Pointer (MSP). */
	(uintptr_t)arch_c_runtime_init,  /* 1: Reset -> Layer 0 CRT init. */
	(uintptr_t)Default_Handler,      /* 2: NMI. */
	(uintptr_t)Default_Handler,      /* 3: HardFault. */
	(uintptr_t)Default_Handler,      /* 4: MemManage. */
	(uintptr_t)Default_Handler,      /* 5: BusFault. */
	(uintptr_t)Default_Handler,      /* 6: UsageFault. */
	(uintptr_t)Default_Handler,      /* 7: Reserved. */
	(uintptr_t)Default_Handler,      /* 8: Reserved. */
	(uintptr_t)Default_Handler,      /* 9: Reserved. */
	(uintptr_t)Default_Handler,      /* 10: Reserved. */
	(uintptr_t)Default_Handler,      /* 11: SVCall. */
	(uintptr_t)Default_Handler,      /* 12: DebugMonitor. */
	(uintptr_t)Default_Handler,      /* 13: Reserved. */
	(uintptr_t)PendSV_Handler,       /* 14: PendSV context switch. */
	(uintptr_t)SysTick_Handler,      /* 15: SysTick timer interrupt. */
};

void SysTick_Handler(void)
{
	/* Invoke runtime-registered timer callback (NULL-safe if unconfigured). */
	__arch_handle_timer_irq();
}

void Default_Handler(void)
{
	/* Halt on unexpected faults rather than returning to corrupted state. */
	for (;;) {
	}
}
