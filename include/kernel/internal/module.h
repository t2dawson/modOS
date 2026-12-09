#ifndef KERNEL_INTERNAL_MODULE_H
#define KERNEL_INTERNAL_MODULE_H

#include <stdint.h>

#include "arch/module_abi.h"

/*
 * Internal Kernel Contract: Module Registration (.mod_init.* / .mod_meta).
 *
 * Visibility: Layer 2 Kernel & Layer 3 Drivers (NEVER exposed to modos_app).
 *
 * Dual-mode registration:
 *   - STATIC build (!MODOS_BUILD_DYNAMIC): emits function pointers into
 *     numbered linker sections (.mod_init.1 .. .mod_init.4) gathered via
 *     KEEP(*(SORT(.mod_init.*))) and executed by the Layer 0 runtime before os_boot_entry().
 *   - DYNAMIC build (MODOS_BUILD_DYNAMIC): emits a mod_module_desc_t metadata
 *     descriptor into .mod_meta so the ELF loader can discover and initialize
 *     relocatable modules at runtime without modifying module source code.
 */
typedef void (*mod_init_fn_t)(void);

#define MOD_META_MAGIC 0x4D4F444Fu /* "MODO" signature for dynamic .mod_meta. */

typedef enum {
	MOD_PRIO_EARLY  = 1U,
	MOD_PRIO_DRIVER = 2U,
	MOD_PRIO_SUBSYS = 3U,
	MOD_PRIO_APP    = 4U
} mod_init_prio_t;

typedef struct mod_module_desc {
	uint32_t magic;
	uint32_t priority;
	const char *name;
	mod_init_fn_t init;
} mod_module_desc_t;

#ifndef MODOS_BUILD_DYNAMIC

#define MOD_INIT_EARLY(fn) \
	static const mod_init_fn_t __mod_init_early_##fn \
		__attribute__((section(".mod_init.1"), used)) = (fn)

#define MOD_INIT_DRIVER(fn) \
	static const mod_init_fn_t __mod_init_driver_##fn \
		__attribute__((section(".mod_init.2"), used)) = (fn)

#define MOD_INIT_SUBSYS(fn) \
	static const mod_init_fn_t __mod_init_subsys_##fn \
		__attribute__((section(".mod_init.3"), used)) = (fn)

#define MOD_INIT_APP(fn) \
	static const mod_init_fn_t __mod_init_app_##fn \
		__attribute__((section(".mod_init.4"), used)) = (fn)

#else /* MODOS_BUILD_DYNAMIC: emit .mod_meta descriptors for dynamic ELF loader. */

#define _MOD_DEFINE_META(tag, prio, fn) \
	static const mod_module_desc_t __mod_meta_##tag##_##fn \
		__attribute__((section(".mod_meta"), used)) = { \
			.magic    = MOD_META_MAGIC, \
			.priority = (prio), \
			.name     = #fn, \
			.init     = (fn), \
		}

#define MOD_INIT_EARLY(fn)  _MOD_DEFINE_META(early,  MOD_PRIO_EARLY,  fn)
#define MOD_INIT_DRIVER(fn) _MOD_DEFINE_META(driver, MOD_PRIO_DRIVER, fn)
#define MOD_INIT_SUBSYS(fn) _MOD_DEFINE_META(subsys, MOD_PRIO_SUBSYS, fn)
#define MOD_INIT_APP(fn)    _MOD_DEFINE_META(app,    MOD_PRIO_APP,    fn)

#endif /* MODOS_BUILD_DYNAMIC */

#endif /* KERNEL_INTERNAL_MODULE_H */
