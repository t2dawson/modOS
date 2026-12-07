#ifndef KERNEL_INTERNAL_MODULE_H
#define KERNEL_INTERNAL_MODULE_H

/*
 * Internal Kernel Contract: Prioritized .mod_init Auto-Registration.
 *
 * Visibility: Layer 2 Kernel & Layer 3 Drivers (NEVER exposed to modos_app).
 *
 * How .mod_init linker sorting works:
 *   Each macro places a function pointer into a numbered input section
 *   (.mod_init.1, .mod_init.2, .mod_init.3). The linker script gathers them
 *   with KEEP(*(SORT(.mod_init.*))) between __mod_init_start and __mod_init_end
 *   so early setup runs before drivers, and drivers run before subsystems,
 *   without any central hard-coded init call list.
 *
 * Note: Libraries containing MOD_INIT_* registrations must be linked with
 * --whole-archive so unreferenced object files are not dropped before sorting.
 */
typedef void (*mod_init_fn_t)(void);

#define MOD_INIT_EARLY(fn) \
	static const mod_init_fn_t __mod_init_early_##fn \
		__attribute__((section(".mod_init.1"), used)) = (fn)

#define MOD_INIT_DRIVER(fn) \
	static const mod_init_fn_t __mod_init_driver_##fn \
		__attribute__((section(".mod_init.2"), used)) = (fn)

#define MOD_INIT_SUBSYS(fn) \
	static const mod_init_fn_t __mod_init_subsys_##fn \
		__attribute__((section(".mod_init.3"), used)) = (fn)

#endif /* KERNEL_INTERNAL_MODULE_H */
