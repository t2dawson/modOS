#ifndef KERNEL_INTERNAL_ALLOC_H
#define KERNEL_INTERNAL_ALLOC_H

#include <stddef.h>

#include "modos_autoconf.h"

/*
 * Internal Kernel Contract: Pluggable Page & Object Allocator.
 *
 * Visibility: Layer 2 Kernel-only (NEVER exposed to modos_app).
 *
 * Removability (MOD_ALLOC == "none"):
 *   - When an allocator module is active (MOD_HAS_ALLOC == 1), emits extern
 *     declarations backed by the selected kernel/alloc/ module.
 *   - When no allocator module is enabled, provides zero-overhead static inline
 *     stubs returning NULL so static-pool RTOS/bare-metal builds link cleanly.
 */

#if defined(MOD_HAS_ALLOC) && MOD_HAS_ALLOC

void *kalloc_pages(size_t count);
void kfree_pages(void *ptr, size_t count);
void *kmalloc(size_t size);
void kfree(void *ptr);

#else

static inline void *kalloc_pages(size_t count)
{
	(void)count;
	return NULL;
}

static inline void kfree_pages(void *ptr, size_t count)
{
	(void)ptr;
	(void)count;
}

static inline void *kmalloc(size_t size)
{
	(void)size;
	return NULL;
}

static inline void kfree(void *ptr)
{
	(void)ptr;
}

#endif /* MOD_HAS_ALLOC */

#endif /* KERNEL_INTERNAL_ALLOC_H */
