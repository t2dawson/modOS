# modOS Architecture Guide

This document describes the converged 5-layer architecture of `modOS`: how every layer hosts independently swappable and removable modules (`MOD_MODULE_<UPPER_NAME>=1`), how `static inline` pass-throughs eliminate unused-layer overhead, how the same 5-layer DAG scales across six OS paradigms, and how boot/ABI contracts support C, C++20, and `#![no_std]` Rust modules.

---

## 1. Unified Layer-Based Module Model (`LAYER 0`..`4`)

`modOS` enforces a strict bottom-up directed acyclic graph (DAG) from silicon to applications. Lower layers **never** include headers from or hardcode symbols belonging to upper layers.

```text
Layer 4: Application (apps/*, examples/*, user services)        [modos_app]
   |  #include "kernel/public/*.h" ONLY (direct call or SVC/ecall)
   v
Layer 3: Device Drivers (drivers/*)                             [modos_drivers]
   |  #include "kernel/internal/{device,module}.h", "hal/*.h"
   v
Layer 2: Kernel Core (kernel/: boot_rtos, sched_*, mm_*, vfs, hv)[modos_kernel]
   |  #include "hal/*.h", "kernel/internal/*.h"
   v
Layer 1: Hardware Abstraction (hal/cpu, hal/uart, or inline)    [modos_hal]
   |  #include "hal/*.h" + Layer 0 arch/soc/board headers
   v
Layer 0: Silicon & Startup (arch/, soc/, boards/, runtime)      [modos_arch]
```

Each layer supports multiple independent modules rather than monolithic per-layer blobs:
- **Layer 0:** `arch`, `soc`, `board`, `runtime`
- **Layer 1:** `hal/cpu`, `hal/uart`, `hal/mem`
- **Layer 2:** `kernel/boot_rtos`, `kernel/boot_baremetal`, `kernel/sched_rr`, `kernel/sched_composite`, `kernel/mm_sv39`, `kernel/vfs`, `kernel/hv`, `kernel/alloc`
- **Layer 3:** `drivers/*` (e.g., `drivers/uart_lm3s`)
- **Layer 4:** `apps/*` / `examples/*`

Users can invent and plug in new modules in any layer via unified `modos_define_*` / `modos_add_module()` helpers and declarative `.conf` files **without editing core CMake scripts**. Every active module automatically registers `MOD_MODULE_<UPPER_NAME>=1` in the generated `${CMAKE_BINARY_DIR}/modos_inc/modos_autoconf.h`, enabling clean compile-time capability checks without manual `#define` bookkeeping.

### Compile-Time Include Isolation (`modos_inc/layer0`..`layer4`)

`cmake/modos_module.cmake` stages isolated per-layer symlink trees under `${CMAKE_BINARY_DIR}/modos_inc/layer0` .. `layer4` alongside the generated `modos_autoconf.h` (plus private `_passthru/` links only for omitted HAL/kernel units, never exposed to `layer4` when `CONFIG_USERSPACE=ON`). Layer 4 applications are physically blocked at compile time from `#include`-ing Layer 0, Layer 1, or Layer 2 internal headers.

---

## 2. Irreducible Layer 0 vs. Full Removability

In `modOS`, **"Everything is a module"** means only the canonical `include/` C interface contracts and the **irreducible Layer 0 hardware boot chain** are permanent:

1. **`soc/startup.c` reset vector:** Provides the architectural vector table / reset entry required by silicon to begin executing after reset.
2. **`board/linker.ld` + `board_config.h`:** Defines physical Flash/RAM regions, clock frequencies, and `.mod_init.*` section placement.
3. **`runtime` (`.data`/`.bss` + `.mod_init`):** Copies `.data` from ROM/Flash (`_sidata`) to SRAM (`_sdata.._edata`), zeroes `.bss` (`_sbss.._ebss`), runs `.mod_init.*`, and hands off `boot_args_t` to weak `os_boot_entry(args)` (or invokes weak `main()` directly when `MOD_KERNEL=none`). All canonical linker symbols (`_sidata`, `_sdata`, `_edata`, `_sbss`, `_ebss`, `_estack`, `__mod_init_start`, `__mod_init_end`) live in `include/arch/runtime.h`.
   - *Why `runtime` stays separate from `Reset_Handler`:* Decoupling `runtime` from the hardware reset vector allows future **non-XIP RAM-loaded targets** (where a bootloader or ELF loader loads the image directly into RAM before jumping to `runtime`) to reuse the exact same runtime setup. `runtime` itself may be written in Assembly, C, C++20, or `#![no_std]` Rust.
4. **`arch` ISA flags:** Target compiler/linker ABI flags (`CPU_FLAGS`, e.g., `-mcpu=cortex-m3 -mthumb`).

### Combinatorial Matrix of Removable Modules

Every implementation module above the irreducible boot chain is independently swappable **and removable**:

| Module | Option / Granularity | When Enabled | When Removed (`none` / omitted) |
| :--- | :--- | :--- | :--- |
| **Context Switch** | `context.s` | Built into `modos_arch` for task switching | Omitted in `MOD_KERNEL=none` and `baremetal` |
| **Granular HAL** | `MOD_HAL` / `hal/cpu`, `hal/uart` | Builds active HAL units into `libmodos_hal.a` | Omitting `hal/uart` while keeping `hal/cpu` turns `include/hal/hal_uart.h` into a `static inline` pass-through to `__soc_uart_*`; `MOD_HAL=none` removes `libmodos_hal.a` entirely |
| **Kernel** | `MOD_KERNEL` | `rtos` or `baremetal` builds `libmodos_kernel.a` | `MOD_KERNEL=none`: `runtime` runs `.mod_init` and `device.h` / `io.h` bind via `static inline` so `Layer 0 + drivers + app` runs with zero kernel or HAL |
| **Scheduler** | `MOD_SCHEDULER` | `rr`, `composite`, or custom `MOD_SCHEDULER_SRC` | `MOD_SCHEDULER=none`: valid in `baremetal` and `none` |
| **Memory Mgmt** | `MOD_MM` | `mpu` or `mmu` (`Sv39`) enforcement | `MOD_MM=none`: `hal_mem_init()` / `hal_mem_switch()` expand to `static inline` no-ops |
| **Allocator** | `MOD_ALLOC` | Page/slab/heap via `include/kernel/internal/alloc.h` | `MOD_ALLOC=none`: static compile-time pools only (`static inline` no-ops) |
| **Drivers** | `MOD_DRIVER_SRCS` | Builds `libmodos_drivers.a` auto-registered in `.mod_init.2` | `MOD_DRIVER_SRCS=""`: omitted; `os_puts()` falls back to HAL/SoC serial |
| **Application** | `MOD_APP_DIR` | Builds `libmodos_app.a` against `modos_public_api` | `MOD_APP_DIR=""`: valid when `CONFIG_ENABLE_LOADER=ON` |
| **Loader** | `CONFIG_ENABLE_LOADER` | Dynamic ELF/app loader in Layer 2 | `OFF`: static firmware image with linked `modos_app` |

### Zero-Overhead Header Contract Pass-Throughs

When a module or sub-module is disabled (`MOD_HAL=none`, `hal/uart` omitted, `MOD_KERNEL=none`, `MOD_MM=none`, or `MOD_ALLOC=none`), the canonical `include/` header switches to `static inline` pass-throughs:
- **1-to-1 and multi-call HAL forwarding:** With `hal/uart` omitted or `MOD_HAL=none`, `include/hal/hal_uart.h` forwards `hal_uart_putc(c)` directly to `__soc_uart_putc(c)` and implements `hal_uart_puts(s)` inline (including `\n` -> `\r\n` normalization) without building `libmodos_hal.a`.
- **Kernel-less direct bindings (`MOD_KERNEL=none`):** `include/kernel/internal/device.h` and `include/kernel/public/io.h` resolve directly to inline/static dispatch so `arch + soc + board + drivers + app` compiles with zero kernel or HAL libraries.

---

## 3. Three Execution Tiers & Configurable OS Spectrum

`modOS` supports three execution tiers:
1. **`MOD_KERNEL=rtos`:** Full kernel boot (`kernel/boot_rtos/`) + pluggable scheduler (`kernel/sched_rr/`, etc.) + conditional `context.s` + optional `mm`/`alloc`/`userspace`/`loader`.
2. **`MOD_KERNEL=baremetal`:** Kernel services (`kernel/device/`, `kernel/io/`, optional `mm`/`alloc`) with `kernel/boot_baremetal/` invoking `main()` -> `hal_cpu_idle()`, without a scheduler or `context.s`.
3. **`MOD_KERNEL=none`:** Irreducible Layer 0 + `runtime` `.mod_init` + direct `main()`. Zero kernel, zero scheduler, and zero HAL libraries (when HAL modules are omitted).

The **exact same 5-layer bottom-up DAG** scales across six OS paradigms without adding extra vertical layers:

| Paradigm | Configuration Shape | How the 5-Layer DAG Maps |
| :--- | :--- | :--- |
| **1. Bare-Metal Firmware** | `MOD_KERNEL=none`, `MOD_HAL=none` | Single execution context; `runtime` runs `.mod_init` and calls `main()` with `static inline` pass-throughs. |
| **2. Unikernel** | `MOD_KERNEL=rtos` or `baremetal`, `MOD_MM=none`, `CONFIG_USERSPACE=OFF` | Single address space, direct function calls across `include/kernel/public/*.h`, dead code stripped by linker. |
| **3. Preemptive RTOS** | `MOD_KERNEL=rtos`, `MOD_SCHEDULER=rr` (or `composite`) | `boot_rtos` + pluggable scheduler + deterministic `PendSV`/trap context switch in Layer 0/1. |
| **4. Full Monolithic OS** | `MOD_KERNEL=rtos`, `MOD_MM=mm_sv39`, `VFS`, `CONFIG_ENABLE_LOADER=ON` | Layer 2 hosts `Sv39` MMU, `VFS`, and ELF `loader`; Layer 3 runs in-kernel drivers; Layer 4 runs isolated user ELFs. |
| **5. Microkernel** | `MOD_KERNEL=rtos`, `CONFIG_USERSPACE=ON`, `SVC`/`ecall` IPC | `SVC`/`ecall` transport sits behind `include/kernel/public/*.h`; drivers and services run unprivileged in Layer 4 over IPC. |
| **6. Host Hypervisor & Guest VM** | Host: `EL2`/`H-ext`/`VT-x` (L0/1) + `kernel/hv/` (L2); Guest: additive `soc/`/`board/`/`drivers/` | Host schedules `vCPU`s in Layer 2 `kernel/hv/` with `virtio-*` backends in Layer 3/4. Guest VMs (full, hardware-assisted, or paravirtualized) swap only `soc/`/`board/`/`drivers/` with zero edits to `kernel/` or `app/`. |

---

## 4. Boot Sequence & Dynamic Module Lifecycle

`modOS` executes a deterministic startup sequence:

```text
Reset_Handler (passes boot_args_t *args; NULL on Cortex-M3)
  -> runtime (.data copy from _sidata, .bss zero)
  -> .mod_init.1 (MOD_INIT_EARLY)
  -> .mod_init.2 (MOD_INIT_DRIVER)
  -> .mod_init.3 (MOD_INIT_SUBSYS)
  -> .mod_init.4 (MOD_INIT_APP)
  -> os_boot_entry(args) [rtos: hal/sched init -> main() -> sched_start();
                          baremetal: hal init -> main() -> hal_cpu_idle() loop]
     OR direct main() [when MOD_KERNEL=none and os_boot_entry is NULL]
```

### Static vs. Dynamic Module Registration (`.mod_init.*` vs. `.mod_meta`)

Identical module source code works in both monolithic static images and dynamically loaded `.elf` modules:
- **Static build (`STATIC`):** `MOD_INIT_DRIVER(fn)` and `MOD_INIT_SUBSYS(fn)` place function pointers into `.mod_init.1`..`.mod_init.4`, sorted by `boards/<board>/linker.ld` (`KEEP(*(SORT(.mod_init.*)))`) and linked with `-Wl,--whole-archive`.
- **Dynamic build (`DYNAMIC` `.elf`):** The same `MOD_INIT_*` macros emit `.mod_meta` (`mod_module_desc_t`) descriptors containing entry/exit metadata and dependency tags so the Layer 2 ELF loader can load, resolve, and initialize modules at runtime without modifying driver or subsystem code.

---

## 5. Future-Proofing ABI Contracts

The permanent contracts in `include/` lock in key ABI invariants before Stage 2+ features land:

- **`tcb_t` Layout (`include/kernel/internal/sched.h`):**
  - `uintptr_t *sp;` is pinned at **offset 0** so assembly context switchers (`PendSV_Handler`, `__arch_start_first_task`) load and store SP directly via `[tcb_ptr]`.
  - `mem_domain_t mem;` carries stack bounds (`stack_base`, `stack_size`) or MMU roots (`page_table_root`).
  - Opaque `uintptr_t sched_priv;` lets pluggable schedulers attach per-task policy state without altering `tcb_t`.
- **Architecture-Width Types:** Uses `uintptr_t`, `size_t`, and configurable `mod_tick_t` (32-bit by default, or 64-bit via `CONFIG_64BIT_TICKS`) across 32-bit Cortex-M, 32/64-bit RISC-V, and x86_64.
- **Weak Arch-to-Kernel Hooks & Early Boot Forwarding:**
  - Standardized weak hooks (`__arch_on_tick`, `__arch_on_reschedule`, `__arch_on_syscall`) keep Layer 0 trap handlers decoupled from Layer 2 policies.
  - `boot_args_t` (`include/arch/runtime.h`) forwards early bootloader/hypervisor registers (e.g., DTB address or hypervisor boot arguments) from `Reset_Handler` -> `runtime` -> `os_boot_entry(args)`.

---

## 6. Multi-Language Module Support (C, C++20, Rust)

Only the canonical `include/**/*.h` C interface headers and low-level CPU context-switch assembly (`context.s`) have fixed language requirements. Every other module across Layers 0–4 can be written in:
- **C:** Freestanding C (`-ffreestanding -nostdlib`) directly implementing `include/` contracts.
- **C++20:** Compiled with `-fno-exceptions -fno-rtti`, using optional `include/cpp/*.hpp` `concept` adapters to verify contracts at compile time before exporting `extern "C"` symbols via `modos_add_module()`.
- **`#![no_std]` Rust:** Compiled as a `staticlib` (`#[repr(C)]` structs, `#[export_name = "..."]`, `#[link_section = ".mod_init.*"]`), with optional `include/rust/` / `bindgen` trait adapters via `modos_add_module()`.
