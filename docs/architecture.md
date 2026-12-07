# modOS Architecture Guide

This document explains the 5-layer bottom-up design of `modOS`, how module boundaries are enforced at compile time, how `.mod_init` auto-registration works, and how the architecture scales to MPU protection, syscalls, filesystems, and RISC-V MMU support.

---

## 1. The 5-Layer Bottom-Up Dependency Hierarchy

`modOS` enforces a strict directed acyclic graph from hardware upward to applications. Lower layers **never** include headers from or hardcode symbols belonging to upper layers.

```text
Layer 4: Application (examples/, user apps)         [modos_app]
   |  #include "kernel/public/*.h" ONLY
   v
Layer 3: Device Drivers (drivers/)                  [modos_drivers]
   |  #include "kernel/internal/{device,module}.h", "hal/*.h"
   v
Layer 2: Kernel Core (kernel/)                      [modos_kernel]
   |  #include "hal/*.h", "kernel/internal/*.h"
   v
Layer 1: Hardware Abstraction Layer (hal/)          [modos_hal]
   |  #include "hal/*.h" + Layer 0 arch/soc/board headers
   v
Layer 0: Silicon & Startup (arch/, soc/, boards/)   [modos_arch]
```

### Why Layer 0 (`arch/`, `soc/`, `boards/`) Stays Stateless & Lock-Free

- **No OS locking primitives:** `arch/` and `soc/` never contain mutexes, semaphores, or sleep queues. Layer 0 exposes only raw atomic/interrupt primitives (`__arch_irq_save`, `__arch_irq_restore`, `__arch_wfi`, `__arch_trigger_context_switch`) and stateless MMIO helpers (`__soc_uart_init`, `__soc_uart_putc`).
- **Portability without `#ifdef` soup:** Moving to a new SoC (e.g., STM32) or ISA (e.g., RISC-V) only requires supplying new `MOD_ARCH_DIR` / `MOD_SOC_DIR` / `MOD_BOARD_DIR` modules that implement the `__arch_*` and `__soc_*` inline contracts expected by `hal/`.
- **Runtime callback dispatch instead of upward ISR coupling:** On ARM Cortex-M3, `SysTick_Handler` in `arch/arm-cm3/startup.c` calls `__arch_handle_timer_irq()`, which invokes a runtime function pointer `s_timer_cb` registered by `hal_timer_init(tick_hz, on_tick)`. Neither `startup.c` nor `hal_cpu.c` ever references `sched_tick` by symbol name—so `MOD_KERNEL=none` builds link cleanly with zero scheduler code.

### Layer 1 (`hal/`)
- Implements the permanent contracts in `include/hal/` (`hal_cpu.h`, `hal_mem.h`, `hal_uart.h`) by delegating to `__arch_*` and `__soc_*`.
- `hal/hal_mem.c` unpacks `mem_domain_t` (`stack_base`, `stack_size`, `page_table_root`) into scalar arguments before calling `__arch_mem_switch(...)`, keeping Layer 0 completely unaware of Layer 1 struct definitions.
- `hal/hal_uart.c` provides early-boot and panic polled serial I/O (including `\n` -> `\r\n` normalization and optional `CONFIG_UART_IRQ_SAFE` critical sections) available before any Layer 3 driver initializes.

### Layer 2 (`kernel/`)
- Contains architecture-independent OS policy:
  - **Boot modules (`kernel/boot/`):** `boot_rtos.c` (`MOD_KERNEL=rtos`) and `boot_baremetal.c` (`MOD_KERNEL=none`). Both declare `extern int main(void) __attribute__((weak));` so static apps and loader-only images (`CONFIG_ENABLE_LOADER=ON`) link without modifying boot code.
  - **Device registry (`kernel/device.c`) & Public I/O (`kernel/io.c`):** `os_puts()` looks up `"uart0"` via `k_dev_find("uart0")` and falls back to `hal_uart_puts()` if no driver is registered.
  - **Pluggable schedulers (`kernel/sched/`):** `sched_rr.c` implements preemptive round-robin scheduling, keeping `uintptr_t *sp;` at **offset 0** of `tcb_t` for assembly context switching (`PendSV_Handler` and `__arch_start_first_task`).

### Layer 3 (`drivers/`)
- Implements device drivers such as `drivers/uart_lm3s.c` on top of Layer 1 HAL (`hal/hal_uart.h`, `hal/hal_cpu.h`) and Layer 2 device/module contracts (`device.h`, `module.h`).
- Drivers never require hardcoded init calls in `boot_rtos.c` or `boot_baremetal.c`.

### Layer 4 (`examples/` & User Applications)
- User applications see **only** `include/kernel/public/` (`io.h`, `task.h`, `time.h`).

---

## 2. Compile-Time Include Isolation (`modos_inc/`)

Rather than passing `-I${CMAKE_SOURCE_DIR}/include` globally (which would let any file silently reach into `kernel/internal/` or `hal/`), the root `CMakeLists.txt` stages isolated symlink trees under `${CMAKE_BINARY_DIR}/modos_inc/`:

| Staged Root | Exposes | Used By |
| :--- | :--- | :--- |
| `modos_inc/arch/` | `arch/crt.h` | `modos_arch` |
| `modos_inc/hal/` | `hal/hal_cpu.h`, `hal_mem.h`, `hal_uart.h` | `modos_hal`, `modos_kernel`, `modos_drivers` |
| `modos_inc/kernel_internal/` | `kernel/internal/*.h` | `modos_kernel`, `modos_drivers` |
| `modos_inc/kernel_public/` | `kernel/public/*.h` (`modos_public_api`) | `modos_kernel`, `modos_drivers`, `modos_app` |

If an application under `modos_app` attempts `#include "kernel/internal/sched.h"` or `#include "hal/hal_cpu.h"`, compilation immediately fails with `No such file or directory`.

---

## 3. Prioritized `.mod_init` Auto-Registration

Modules register initialization functions without touching central boot code using macros in `include/kernel/internal/module.h`:

```c
MOD_INIT_EARLY(fn);   /* Placed in .mod_init.1 — runs first  */
MOD_INIT_DRIVER(fn);  /* Placed in .mod_init.2 — runs second */
MOD_INIT_SUBSYS(fn);  /* Placed in .mod_init.3 — runs third  */
```

1. **Linker Section Placement:** Each macro creates a `static const mod_init_fn_t` pointer tagged with `__attribute__((section(".mod_init.<priority>"), used))`.
2. **Linker Sorting (`boards/lm3s6965evb/linker.ld`):**
   ```ld
   .mod_init :
   {
       . = ALIGN(4);
       __mod_init_start = .;
       KEEP(*(SORT(.mod_init.*)))
       __mod_init_end = .;
       . = ALIGN(4);
       _etext = .;
   } > FLASH
   ```
   `SORT(.mod_init.*)` orders `.mod_init.1`, `.mod_init.2`, and `.mod_init.3` deterministically in Flash, and `_etext` is placed right after `.mod_init` so `.data`'s Flash load image (`AT (_etext)`) never overlaps the init table.
3. **Whole-Archive Linking:** Because driver object files are otherwise unreferenced by `boot_rtos.c`, `kernel.elf` links `modos_drivers` and `modos_kernel` (alongside `modos_arch` and `modos_app`) inside `-Wl,--whole-archive ... -Wl,--no-whole-archive` so `.mod_init.*` symbols are never stripped by the linker.
4. **Boot Execution:** `kernel_boot()` iterates `__mod_init_start` to `__mod_init_end` and invokes each registered function pointer in priority order.

---

## 4. Roadmap

The permanent contracts already include extension points for upcoming stages:
- **Stage 2 — Cooperative Yield & Timed Sleep:** `os_task_yield()` in `include/kernel/public/task.h`, `os_sleep_ms()` / `os_get_ticks()` in `include/kernel/public/time.h`, and `tcb_t.wake_tick` in `include/kernel/internal/sched.h`.
- **Stage 3 — ARMv7-M MPU Task Isolation:** `CONFIG_ENABLE_MPU`, power-of-2 `CONFIG_TASK_STACK_SIZE` alignment, and `hal_mem_switch(&next_tcb->mem)` hooking `__arch_mem_switch()`.
- **Stage 4 — SVC Syscalls, VFS/Filesystems & Dynamic ELF Loader:** `CONFIG_ENABLE_LOADER` (weak `main()` allows loader-only boots with `MOD_APP_DIR=""`), plus `kernel/mm/`, `kernel/sync/`, and `kernel/vfs/`.
- **Stage 5 — RISC-V (RV32/RV64) & MMU Support:** `hal_irq_state_t` typed as `uintptr_t`, `mem_domain_t.page_table_root`, and `CONFIG_ENABLE_MMU` wired through a new `arch/riscv/` module without modifying `kernel/`.
