# modOS — The Modular Operating System

**modOS** is an embedded and systems operating system built around a single core philosophy: **"Everything is a module."**

Permanent, narrow C interface contracts live in `include/`, while every implementation layer (`crt0`, `arch`, `soc`, `board`, `hal`, `boot`, `scheduler`, `drivers`, `app`) is an independent, swappable CMake module (`modos_arch`, `modos_hal`, `modos_kernel`, `modos_drivers`, `modos_app`). Any layer can be mixed, matched, replaced out-of-tree, or disabled (including scheduler-free bare-metal execution via `-DMOD_KERNEL=none`) without editing core `modOS` source files.

---

## 5-Layer Architecture

`modOS` enforces a strict bottom-up dependency hierarchy with zero upward includes—validated at compile time via isolated per-layer include staging (`modos_inc/`):

```text
+-------------------------------------------------------------------------+
| Layer 4: Application (examples/, user apps)                 [modos_app] |
|          Exposed ONLY to include/kernel/public/ (io.h, task.h, time.h)  |
+-------------------------------------------------------------------------+
                                    |
                                    v
+-------------------------------------------------------------------------+
| Layer 3: Device Drivers (drivers/)                      [modos_drivers] |
|          Auto-registered via MOD_INIT_DRIVER (.mod_init.2)              |
+-------------------------------------------------------------------------+
                                    |
                                    v
+-------------------------------------------------------------------------+
| Layer 2: Kernel Core (kernel/)                           [modos_kernel] |
|          boot/ (rtos or baremetal), sched/ (sched_rr.c), device.c, io.c |
+-------------------------------------------------------------------------+
                                    |
                                    v
+-------------------------------------------------------------------------+
| Layer 1: Hardware Abstraction Layer (hal/)                  [modos_hal] |
|          hal_cpu.c, hal_mem.c, hal_uart.c (arch/SoC-agnostic C wrappers)|
+-------------------------------------------------------------------------+
                                    |
                                    v
+-------------------------------------------------------------------------+
| Layer 0: Silicon & Startup (arch/, soc/, boards/)          [modos_arch] |
|          crt0.c, startup.c, context.s, MMIO regs, linker.ld, board.cmake|
+-------------------------------------------------------------------------+
```

---

## Swappable Module & Config Quick Reference

| CMake Variable | Default | Description |
| :--- | :--- | :--- |
| `TARGET_BOARD` | `lm3s6965evb` | Selects board defaults (`board.cmake`, `board_config.h`, `linker.ld`). |
| `MOD_KERNEL` | `rtos` | Kernel mode: `rtos` (preemptive scheduler) or `none` (bare-metal loop). |
| `MOD_SCHEDULER` | `rr` | Scheduler variant under `kernel/sched/` (when `MOD_KERNEL=rtos`). |
| `MOD_SCHEDULER_SRC` | `kernel/sched/sched_rr.c` | Out-of-tree override path for a custom scheduler `.c` module. |
| `MOD_APP_DIR` | `examples/01_uart_multitask` | Path to Layer 4 application module directory (`modos_app`). |
| `MOD_DRIVER_SRCS` | `drivers/uart_lm3s.c` | Semicolon-separated Layer 3 driver sources (empty = HAL fallback). |
| `MOD_CRT_SRC`, `MOD_ARCH_DIR`, `MOD_SOC_DIR`, `MOD_BOARD_DIR`, `MOD_HAL_DIR`, `MOD_BOOT_SRC` | Board/repo defaults | Out-of-tree overrides for CRT0, CPU arch, SoC, board, HAL, and boot modules. |
| `CONFIG_TICK_HZ`, `CONFIG_MAX_TASKS`, `CONFIG_TASK_STACK_SIZE`, `CONFIG_IDLE_STACK_SIZE`, `CONFIG_UART_IRQ_SAFE`, `CONFIG_ENABLE_MPU`, `CONFIG_ENABLE_MMU`, `CONFIG_ENABLE_LOADER`, `CONFIG_TICKLESS_IDLE` | `100`, `8`, `1024`, `256`, `1`, `0`, `0`, `0`, `0` | Kernel build-time configuration knobs guarded by `CMakeLists.txt` and `config_check.h`. |

---

## Quick Start

### 1. Prerequisites (Ubuntu / WSL2)

```bash
sudo apt update
sudo apt install -y gcc-arm-none-eabi cmake qemu-system-arm
```

### 2. Clone & Build Default 2-Task RTOS Example

```bash
git clone <your-modos-repo-url> modOS
cd modOS

cmake -B build
cmake --build build
```

Run on QEMU (`Ctrl-A` then `X` to exit):

```bash
qemu-system-arm -M lm3s6965evb -nographic -icount shift=3 -kernel build/kernel.elf
```

Expected output:

```text
Task 1 running
Task 1 running
Task 2 running
Task 2 running
...
```

### 3. Build & Run in Bare-Metal (No-Kernel) Mode

Swap out the RTOS boot/scheduler for `MOD_KERNEL=none` and build `examples/02_baremetal_uart`:

```bash
cmake -B build_baremetal -DMOD_KERNEL=none -DMOD_APP_DIR=examples/02_baremetal_uart
cmake --build build_baremetal
qemu-system-arm -M lm3s6965evb -nographic -icount shift=3 -kernel build_baremetal/kernel.elf
```

Expected output:

```text
modOS bare-metal mode (MOD_KERNEL=none) running!
```

---

## Documentation

- [Architecture Guide](docs/architecture.md) — 5-layer isolation, `modos_inc/` compile-time staging, `.mod_init` linker sorting, and roadmap.
- [Modules & Configuration Reference](docs/modules_and_config.md) — Every `MOD_*` override, `CONFIG_*` parameter, and build-time safety guard.
- [Writing a Module](docs/writing_a_module.md) — Tutorials for custom schedulers, auto-registered Layer 3 drivers, and standalone applications.
- [Architecture & Verification Rubric](docs/ARCHITECTURE_RUBRIC.md) — Design rules and pre-completion checklist. For any new modifications to `modOS`, run through `docs/ARCHITECTURE_RUBRIC.md` to ensure the rubric is met.
