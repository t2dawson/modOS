#ifndef HAL_MEM_H
#define HAL_MEM_H

#include <stddef.h>
#include <stdint.h>

/*
 * Layer 1 Hardware Abstraction Contract: Memory Protection & Address Spaces.
 *
 * Visibility: Layer 1 (hal/) and Layer 2 (kernel/) ONLY.
 *
 * mem_domain_t carries architecture-neutral region metadata so the same TCB
 * contract supports no-protection stubs, ARM MPU stack bounds, or MMU page
 * table roots without conditional types in the kernel.
 */
typedef struct {
	uintptr_t stack_base;
	size_t stack_size;
	uintptr_t page_table_root;
} mem_domain_t;

void hal_mem_init(void);
void hal_mem_switch(const mem_domain_t *domain);

#endif /* HAL_MEM_H */
