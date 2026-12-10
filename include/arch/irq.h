#ifndef ARCH_IRQ_H
#define ARCH_IRQ_H

/*
 * Capability: PROVIDES_EXCLUSIVE ARCH
 *
 * Layer 0 Standardized Arch-to-Kernel Weak Hooks.
 *
 * Visibility: Layer 0 (arch/, soc/) and Layer 2 (kernel/) overrides.
 *
 * Architecture exception handlers (SysTick_Handler, PendSV_Handler fallback,
 * SVC_Handler) route through these weak hooks rather than hardcoding Layer 2
 * scheduler or syscall symbols. Default empty implementations live in arch/
 * so bare-metal and zero-kernel builds link cleanly.
 */
void __arch_on_tick(void);
void __arch_on_reschedule(void);
void __arch_on_syscall(void);

#endif /* ARCH_IRQ_H */
