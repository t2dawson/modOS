# modOS Design & Verification Rubric

Before finishing ANY code generation, module addition, or refactoring task in `modOS`, verify all changes against every rule below. If any check fails, fix the code before reporting completion.

---

## 1. Core Philosophies

### Philosophy 1 — "Everything is a module"
- **Narrow permanent contracts (`include/`):** `include/` defines permanent, narrow C interface contracts; all implementations (`arch`, `soc`, `boards`, `hal`, `boot`, `scheduler`, `mm`, `drivers`, `app`) are swappable modules selected at CMake configure time.
- **Out-of-tree CMake overrides:** Users can replace any module via CMake overrides (`MOD_CRT_SRC`, `MOD_ARCH_DIR`, `MOD_SOC_DIR`, `MOD_BOARD_DIR`, `MOD_HAL_DIR`, `MOD_BOOT_SRC`, `MOD_SCHEDULER`, `MOD_SCHEDULER_SRC`, `MOD_DRIVER_SRCS`, `MOD_APP_DIR`) without editing core `modOS` source files.
- **Prioritized `.mod_init` self-registration:** Subsystems and drivers self-register via prioritized `.mod_init` linker sections (`MOD_INIT_EARLY` -> `.mod_init.1`, `MOD_INIT_DRIVER` -> `.mod_init.2`, `MOD_INIT_SUBSYS` -> `.mod_init.3`) rather than hardcoded init calls in `kernel/boot/boot_rtos.c` or `kernel/boot/boot_baremetal.c`.

### Philosophy 2 — "Improve on Zephyr/Linux/FreeRTOS"
- **NO preprocessor token-pasting macro magic:** Avoid Zephyr-style `DT_INST_FOREACH_*` preprocessor code generation. Use plain, IDE-navigable C structs, `static inline` helpers, and function-pointer vtables/callbacks (`k_device_t`, `hal_timer_cb_t`).
- **NO hardcoded upward ISR or hook names across layers:** Register interrupt callbacks dynamically at runtime (e.g., `hal_timer_init(tick_hz, on_tick)` / `hal_timer_init(tick_hz, sched_tick)`) so Layer 0 (`startup.c`) and Layer 1 (`hal_cpu.c`) never reference Layer 2 (`sched_tick`) directly.
- **NO giant monolithic files with `#ifdef` spaghetti:** Put each module variant in its own `.c` file selected at CMake configure time (e.g., `kernel/sched/sched_rr.c`, `kernel/boot/boot_rtos.c`, `kernel/boot/boot_baremetal.c`).

---

## 2. Strict 5-Layer Bottom-Up Dependency Hierarchy (Zero Upward Includes)

Verify `#include` statements and per-module `target_include_directories` across all five layers:

1. **Layer 0 (`arch/`, `soc/`, `boards/`):**
   - Stateless hardware registers, assembly context switching, vector tables, board clock/memory/linker maps, and `crt0`.
   - **MUST NOT** `#include` anything from `hal/`, `kernel/`, `drivers/`, or `examples/`/`app/`. Allowed headers: `<stdint.h>`, `<stddef.h>`, `<stdbool.h>`, `include/arch/crt.h`, and Layer 0 headers.
   - **MUST NOT** contain OS locking primitives (mutexes/semaphores); synchronization belongs in upper layers.
2. **Layer 1 (`hal/`):**
   - 100% architecture-, SoC-, and board-agnostic hardware abstraction (`hal_cpu.c`, `hal_mem.c`, `hal_uart.c`).
   - **MUST NOT** contain architecture-specific register names, inline assembly (outside Layer 0 primitives), or `#include "kernel/..."`. Calls downward **ONLY** to `__arch_*` and `__soc_*` primitives and exposes `include/hal/*.h`.
3. **Layer 2 (`kernel/`):**
   - Portable OS core (`boot/`, `sched/`, `device.c`, `io.c`, future `mm/`, `sync/`, `vfs/`).
   - Interacts with hardware **ONLY** through `include/hal/*.h`.
   - Declares `extern int main(void) __attribute__((weak));` in boot modules (`boot_rtos.c`, `boot_baremetal.c`) so both static RTOS apps and standalone ELF loader builds link cleanly without modifying boot code.
4. **Layer 3 (`drivers/`):**
   - High-level device, sensor, and filesystem drivers (e.g., `drivers/uart_lm3s.c`).
   - Interacts **ONLY** with `include/kernel/internal/device.h`, `include/kernel/internal/module.h`, `include/kernel/internal/kernel_config.h`, `include/kernel/public/*`, and `include/hal/*` (when wrapping low-level bus primitives). Registers via `MOD_INIT_DRIVER(...)`.
5. **Layer 4 (`examples/` & User Apps):**
   - Compiled **ONLY** with `include/kernel/public/` (`modos_public_api`). Physically blocked at compile time from including `include/kernel/internal/`, `include/hal/`, `include/arch/`, `arch/`, `soc/`, or `boards/`.

---

## 3. Build-Time & Hardware Safety Rules

- **Configure/Compile-Time Guards:** Invalid module combinations (`CONFIG_ENABLE_MPU && CONFIG_ENABLE_MMU`, `MOD_KERNEL=rtos` without a valid scheduler, empty `MOD_APP_DIR` with `CONFIG_ENABLE_LOADER=OFF`, `CONFIG_MAX_TASKS < 2`, or non-power-of-2 `CONFIG_TASK_STACK_SIZE`) **MUST** fail fast via CMake `message(FATAL_ERROR ...)` or `#error` in `include/kernel/internal/config_check.h`.
- **Per-Module CMake Libraries:** Each layer compiles into its own static archive (`modos_arch`, `modos_hal`, `modos_kernel`, `modos_drivers`, `modos_app`) via per-directory `CMakeLists.txt` files, linking `modos_drivers`, `modos_kernel`, `modos_arch`, and `modos_app` with `-Wl,--whole-archive` so `.mod_init.*`, `.isr_vector`, and weak `main()` overrides are never dropped.
- **Silicon-Accurate Register Access:** SoC register primitives and drivers must check hardware status flags (e.g., UART TX FIFO full `while ((UART0->FR & UART_FR_TXFF_Msk) != 0U) {}`) so firmware runs identically on real silicon and QEMU.
- **ABI & Memory Alignment:** Keep `uintptr_t *sp;` at **offset 0** of `tcb_t` for assembly context switching (`PendSV_Handler` and `__arch_start_first_task`), maintain 8-byte stack alignment (`AAPCS`), and keep `CONFIG_TASK_STACK_SIZE` a positive power of 2 for MPU/MMU alignment.

---

## 4. Code Quality & Verification Checklist (Run Before Completing Any Task)

1. **Comments:** Every new or modified C, header, assembly, and CMake file must include clear, concise comments explaining layer boundaries, hardware register bitfields, callback flows, and public vs. internal API contracts.
2. **Clean Compile:** Build with `-Wall -Wextra -ffreestanding -nostdlib` with **zero compiler or linker warnings**.
3. **Include Isolation Audit:** Verify `grep -rn '#include'` and `build/compile_commands.json` confirm zero upward includes across all 5 layers.
4. **Mode Verification:** Confirm both `-DMOD_KERNEL=rtos` and `-DMOD_KERNEL=none` configure and compile cleanly, and verify runtime behavior in QEMU (`qemu-system-arm -M lm3s6965evb -nographic -icount shift=3 -kernel build/kernel.elf`).
