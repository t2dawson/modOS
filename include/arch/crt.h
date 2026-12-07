#ifndef ARCH_CRT_H
#define ARCH_CRT_H

/*
 * Layer 0 Startup-to-CRT Contract.
 *
 * Implemented by the C runtime module (e.g., arch/common/crt0.c) and invoked
 * as the reset entry point from the architecture vector table / startup code.
 * Keeps vector tables independent of linker-symbol copy/zero details.
 */
__attribute__((noreturn)) void arch_c_runtime_init(void);

#endif /* ARCH_CRT_H */
