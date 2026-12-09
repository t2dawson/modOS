#ifndef ARCH_MODULE_ABI_H
#define ARCH_MODULE_ABI_H

/*
 * Shared Module ABI Contract (Layers 0-3).
 *
 * MOD_FUNC_IMPL(contract_fn, impl_fn) binds a permanent include/ contract
 * symbol directly to an internal implementation via a linker alias while
 * enforcing exact signature matching at compile time via __typeof__ (typeof).
 * Produces zero wrapper instructions even at -O0.
 */
#define MOD_FUNC_IMPL(contract_fn, impl_fn) \
	extern __typeof__(contract_fn) contract_fn __attribute__((alias(#impl_fn)))

#endif /* ARCH_MODULE_ABI_H */
