#ifndef HAL_MEM_H
#define HAL_MEM_H

#include <stddef.h>
#include <stdint.h>

#include "modos_autoconf.h"

/*
 * Layer 1 Hardware Abstraction Contract: Memory Protection & Address Spaces.
 *
 * Visibility: Layer 1 (hal/) and Layer 2 (kernel/) ONLY.
 *
 * Granular removability:
 *   - When MOD_MODULE_HAL_MEM (or MOD_MODULE_HAL) is enabled, emits extern
 *     declarations implemented by hal/hal_mem.c.
 *   - When omitted, expands to zero-overhead static inline pass-throughs to
 *     Layer 0 __arch_mem_* primitives (which are no-ops when MPU/MMU is off).
 */
typedef struct {
	uintptr_t stack_base;
	size_t stack_size;
	uintptr_t page_table_root;
} mem_domain_t;

#if defined(MOD_MODULE_HAL_MEM) || defined(MOD_MODULE_HAL)

void hal_mem_init(void);
void hal_mem_switch(const mem_domain_t *domain);

#else /* Granular pass-through: hal_mem omitted -> inline to Layer 0 __arch_mem_*. */

#include "_passthru/arch/arch_mem.h"

static inline void hal_mem_init(void)
{
	__arch_mem_init();
}

static inline void hal_mem_switch(const mem_domain_t *domain)
{
	if (domain == NULL) {
		return;
	}

	__arch_mem_switch(domain->stack_base, domain->stack_size,
	                  domain->page_table_root);
}

#endif /* MOD_MODULE_HAL_MEM */

#endif /* HAL_MEM_H */
