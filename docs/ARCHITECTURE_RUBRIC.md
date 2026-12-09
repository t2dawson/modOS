# modOS Design & Verification Rubric

Before finishing ANY code generation, module addition, or refactoring task in `modOS`, verify all changes against every rule below. If any check fails, fix the code before reporting completion.

---

## 1. Core Philosophies

### Philosophy 1 — "Everything is a module"
- **Irreducible base + canonical `include/` contracts:** Only the canonical C interface contracts in `include/` and the irreducible Layer 0 hardware boot chain (`soc/startup.c` reset vector, `board/linker.ld` + `board_config.h`, `runtime` `.data`/`.bss` + `.mod_init` implementable in Assembly, C, C++20, or `#![no_std]` Rust, and `arch` ISA flags) are permanent. Every implementation module across Layers 0–4 (`context.s`, `hal/cpu`, `hal/uart`, `kernel`, `scheduler`, `mm`, `alloc`, `drivers`, `app`, `loader`) is independently swappable **and removable**.
- **Declarative `.conf` & append-only modules:** Users can swap, add, or disable any module via `.conf` files (`-DMOD_CONFIG=configs/...`, `modos_include()`, `modos_add_module()`, `modos_define_*`) or CLI `-D` overrides without editing core `modOS` CMake scripts or source files. Every active module registers `MOD_MODULE_<UPPER_NAME>=1` in `${CMAKE_BINARY_DIR}/modos_inc/modos_autoconf.h`.
- **Zero-overhead `MOD_*=none` & partial-HAL pass-throughs:** When `MOD_HAL=none` (or an individual HAL unit like `hal/uart` is omitted), `include/hal/*.h` provides `static inline` forwarding to `__arch_*` / `__soc_*` without building unused HAL objects. When `MOD_MM=none` or `MOD_ALLOC=none`, contracts expand to `static inline` no-ops. When `MOD_KERNEL=none`, `runtime` runs `.mod_init` and `device.h`/`io.h` bind directly with zero kernel or HAL libraries.
- **Static & dynamic `.mod_init` registration:** `MOD_INIT_EARLY` (`.mod_init.1`), `MOD_INIT_DRIVER` (`.mod_init.2`), `MOD_INIT_SUBSYS` (`.mod_init.3`), and `.mod_init.4` (`APP` / `main()`) drive static boot order and emit `.mod_meta` (`mod_module_desc_t`) in `DYNAMIC` builds.
- **Multi-language modules:** Modules across Layers 0–4 (outside `include/**/*.h` and `context.s`) can be written in C, C++20 (`-fno-exceptions -fno-rtti` + `concept` adapters), or `#![no_std]` Rust (`#[repr(C)]` + `staticlib` + `#[link_section = ".mod_init.*"]`) via `modos_add_module()`.

### Philosophy 2 — "Improve on Zephyr/Linux/FreeRTOS"
- **NO Kconfig / token-pasting macro soup:** Avoid Zephyr-style `DT_INST_FOREACH_*` preprocessor code generation. Use declarative `.conf` files (`modos_autoconf.h`), plain IDE-navigable C structs, `static inline` helpers, `MOD_FUNC_IMPL(contract_fn, impl_fn)` (`extern typeof(contract_fn) contract_fn __attribute__((alias(#impl_fn)))`), and `ops` vtables (`k_device_t`, `sched_ops_t`, `hal_ops_t`).
- **NO hardcoded upward ISR or hook names across layers:** Use runtime callback registration (`hal_timer_init(tick_hz, on_tick)`) and standardized weak arch-to-kernel hooks (`__arch_on_tick`, `__arch_on_reschedule`, `__arch_on_syscall`) so Layer 0 (`startup.c`) and Layer 1 (`hal_cpu.c`) never hardcode Layer 2 (`sched_tick`) symbols.
- **NO giant monolithic files with `#ifdef` spaghetti:** Put each module variant in its own `.c`/`.cpp`/`.rs` file selected by CMake (e.g., `sched_rr.c`, `sched_composite.c`, `boot_rtos.c`, `boot_baremetal.c`).

---

## 2. Strict 5-Layer Bottom-Up Dependency Hierarchy (Zero Upward Includes)

Verify `#include` statements and per-layer `modos_inc/` include directories across `LAYER 0`..`4`:

1. **Layer 0 (`arch/`, `soc/`, `boards/`, `runtime`):**
   - Stateless hardware registers, conditional assembly context switching (`context.s` omitted when `MOD_KERNEL != "rtos"`), vector tables, board clock/memory/linker maps, `boot_args_t`, and `runtime` (Assembly, C, C++20, or `#![no_std]` Rust). Strictly `STATIC`.
   - **MUST NOT** `#include` anything from `hal/`, `kernel/`, `drivers/`, or `examples/`/`app/`. Allowed headers: `<stdint.h>`, `<stddef.h>`, `<stdbool.h>`, `include/arch/*.h` (`runtime.h`, `irq.h`, `module_abi.h`), `modos_autoconf.h`, and Layer 0 headers.
   - **MUST NOT** contain OS locking primitives (mutexes/semaphores).
2. **Layer 1 (`hal/`):**
   - Architecture-, SoC-, and board-agnostic hardware abstraction (`hal/cpu`, `hal/mem`, `hal/uart`), or `static inline` pass-throughs when omitted/`MOD_HAL=none`. Strictly `STATIC`.
   - **MUST NOT** contain architecture-specific register names, inline assembly (outside Layer 0 primitives), or `#include "kernel/..."`. Calls downward **ONLY** to `__arch_*` and `__soc_*` primitives.
3. **Layer 2 (`kernel/`):**
   - Portable OS core (`boot_rtos/`, `boot_baremetal/`, `sched_rr/`, `device/`, `io/`, future `mm_*`, `alloc_*`, `vfs`, `hv`). `STATIC` by default (opt-in `ALLOW_DYNAMIC TRUE` for subsystems).
   - Interacts with hardware **ONLY** through `include/hal/*.h` and `ARCH_HAS_*` / `SOC_HAS_*` capability flags.
   - Declares `extern int main(void) __attribute__((weak));` in boot modules so static apps and standalone loader builds link cleanly.
4. **Layer 3 (`drivers/`):**
   - Device, bus, and filesystem drivers (`STATIC` or `DYNAMIC`).
   - Interacts **ONLY** with `include/kernel/internal/device.h`, `include/kernel/internal/module.h`, `include/kernel/internal/kernel_config.h`, `include/kernel/public/*`, and `include/hal/*`. Registers via `MOD_INIT_DRIVER(...)`.
5. **Layer 4 (`examples/`, `apps/`):**
   - User applications and microkernel services (`STATIC` or `DYNAMIC`).
   - Compiled **ONLY** with `include/kernel/public/` (`modos_public_api`). Physically blocked at compile time from including `include/kernel/internal/`, `include/hal/`, `include/arch/`, `arch/`, `soc/`, or `boards/`—including under `CONFIG_USERSPACE=ON`, where calls cross `SVC`/`ecall` behind `include/kernel/public/*.h`.

---

## 3. Build-Time & Hardware Safety Rules

- **Configure/Compile-Time Dependency & Privilege Guards:**
  - Missing mandatory Layer 0 boot artifacts (`startup.c`, `linker.ld`, `board_config.h`, `runtime`, `arch` ISA flags) -> `FATAL_ERROR`
  - `DYNAMIC` modules without `CONFIG_ENABLE_LOADER=ON` or with `MOD_KERNEL == "none"` -> `FATAL_ERROR`
  - `MOD_KERNEL == "rtos"` without a valid scheduler, or active scheduler when `MOD_KERNEL != "rtos"` -> `FATAL_ERROR`
  - `mm`, `loader`, or `alloc` enabled when `MOD_KERNEL == "none"` -> `FATAL_ERROR`
  - `CONFIG_USERSPACE=ON` without active `mm` module + `ARCH_HAS_MPU`/`ARCH_HAS_MMU`, or Layer 4 accessing Layer 0/1 headers -> `FATAL_ERROR` / compile error
  - `CONFIG_ENABLE_MPU && CONFIG_ENABLE_MMU` -> `FATAL_ERROR` / `#error`
  - Zero Layer 4 app modules (`modos_add_*_app`) with `CONFIG_ENABLE_LOADER=OFF` -> `FATAL_ERROR`
  - `CONFIG_MAX_TASKS < 2` or non-power-of-2 `CONFIG_TASK_STACK_SIZE` -> `FATAL_ERROR` / `#error` in `include/kernel/internal/config_check.h`
- **Per-Module CMake Libraries & Conditional `context.s`:** Active modules compile via `modos_define_*` into per-module static archives (`libmodos_<name>.a`) or `DYNAMIC` ELFs (`build/rootfs/modules/`, `build/rootfs/bin/`). `context.s` is omitted when `MOD_KERNEL != "rtos"`. Static archives containing `.mod_init.*`, `.isr_vector`, or weak `main()` overrides link with `-Wl,--whole-archive`.
- **Silicon-Accurate Register Access:** SoC primitives and drivers must poll hardware status flags (e.g., `while ((UART0->FR & UART_FR_TXFF_Msk) != 0U) {}`).
- **ABI, Types & Memory Alignment:** Keep `uintptr_t *sp;` at **offset 0** of `tcb_t` (followed by `mem_domain_t mem` and opaque `uintptr_t sched_priv`); use `uintptr_t`, `size_t`, and configurable `mod_tick_t`; maintain 8-byte `AAPCS` stack alignment; keep `CONFIG_TASK_STACK_SIZE` a positive power of 2.

---

## 4. Code Quality & Verification Checklist (Run Before Completing Any Task)

1. **Comments:** Every new or modified C, C++, Rust, header, assembly, `.conf`, and CMake file includes clear, concise comments explaining layer boundaries, hardware register bitfields, callback/alias bindings, and public vs. internal API contracts.
2. **Unified Layer Isolation (`LAYER 0`..`4`):** Verify staged `modos_inc/` include directories, `grep -rn '#include'`, and `build/compile_commands.json` confirm zero upward includes across all 5 layers.
3. **`MOD_MODULE_<NAME>` Header Pass-Through Compliance:** Verify `MOD_HAL=none`, partial HAL (e.g., `hal/cpu` without `hal/uart`), `MOD_KERNEL=none`, `MOD_MM=none`, and `MOD_ALLOC=none` compile via `static inline` pass-throughs with zero stub archive overhead.
4. **`MOD_FUNC_IMPL` Type-Checked Aliasing:** Verify all `MOD_FUNC_IMPL(contract_fn, impl_fn)` bindings pass `typeof()` signature checks with zero wrapper overhead at `-O0`.
5. **Conditional `context.s` & Clean Compile:** Build with `-Wall -Wextra -ffreestanding -nostdlib` with **zero compiler or linker warnings**, and confirm `context.s` is omitted when `MOD_KERNEL != "rtos"`.
6. **`CONFIG_USERSPACE` & Capability Guards:** Verify `CONFIG_USERSPACE=ON` requires `mm` + `ARCH_HAS_MPU`/`ARCH_HAS_MMU` and blocks Layer 4 from Layer 0/1 headers, and confirm `ARCH_HAS_*` / `SOC_HAS_*` guards reject unsupported configs.
7. **Multi-Config QEMU Boot Verification:** Confirm clean builds and expected runtime output in QEMU (`qemu-system-arm -M lm3s6965evb -nographic -icount shift=3 -kernel ...`) across:
   - `rtos` (`MOD_KERNEL=rtos`)
   - `baremetal` (`MOD_KERNEL=baremetal`)
   - `raw` (`MOD_KERNEL=none`, `MOD_HAL=none`)
   - partial HAL (e.g., `hal/cpu` enabled, `hal/uart` omitted)
   - `L0 + drivers + app` (`MOD_KERNEL=none` with Layer 3 driver + Layer 4 app)
   - driver-less RTOS (`MOD_KERNEL=rtos` with zero HAL and zero drivers).
