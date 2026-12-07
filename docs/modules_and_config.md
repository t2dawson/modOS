# Modules & Configuration Reference

Every implementation layer and kernel parameter in `modOS` can be customized at CMake configure time (`cmake -B build -D<VAR>=<VAL>`).

---

## 1. Swappable CMake Module Variables

| Variable | Default | Purpose |
| :--- | :--- | :--- |
| `TARGET_BOARD` | `lm3s6965evb` | Selects `boards/<TARGET_BOARD>/` (provides `board.cmake`, `board_config.h`, `linker.ld`). |
| `MOD_BOARD_DIR` | `boards/${TARGET_BOARD}` | Out-of-tree override path for a custom board directory. |
| `MOD_ARCH_DIR` | `arch/${TARGET_ARCH}` | Out-of-tree override path for Layer 0 architecture code (`startup.c`, `context.s`, `arch_cpu.h`, `arch_mem.h`). `TARGET_ARCH` defaults from `board.cmake` (`arm-cm3`). |
| `MOD_SOC_DIR` | `soc/${TARGET_SOC}` | Out-of-tree override path for Layer 0 SoC registers and primitives (`lm3s6965_regs.h`, `soc_uart.h`). `TARGET_SOC` defaults from `board.cmake` (`lm3s6965`). |
| `MOD_CRT_SRC` | `arch/common/crt0.c` | Override C runtime startup file implementing `arch_c_runtime_init()`. |
| `MOD_HAL_DIR` | `hal` | Override Layer 1 HAL implementation directory (`hal_cpu.c`, `hal_mem.c`, `hal_uart.c`). |
| `MOD_KERNEL` | `rtos` | Selects kernel execution mode: `rtos` (preemptive kernel + scheduler) or `none` (bare-metal firmware loop without scheduler). |
| `MOD_BOOT_SRC` | `kernel/boot/boot_rtos.c` (or `boot_baremetal.c`) | Override Layer 2 boot source implementing `kernel_boot()`. Automatically tracks `MOD_KERNEL` when left unset. |
| `MOD_SCHEDULER` | `rr` | Selects `kernel/sched/sched_<MOD_SCHEDULER>.c` when `MOD_KERNEL=rtos` (set `none` only if `MOD_KERNEL=none` or overriding via `MOD_SCHEDULER_SRC`). |
| `MOD_SCHEDULER_SRC` | `kernel/sched/sched_${MOD_SCHEDULER}.c` | Out-of-tree override path for a custom scheduler `.c` module. |
| `MOD_DRIVER_SRCS` | `drivers/uart_lm3s.c` | Semicolon-separated list of Layer 3 driver `.c` files compiled into `modos_drivers`. Pass `-DMOD_DRIVER_SRCS=""` to build driverless (using `hal_uart_puts()` fallback). |
| `MOD_APP_DIR` | `examples/01_uart_multitask` | Path to a Layer 4 application directory containing a `CMakeLists.txt` defining `modos_app`. May be empty only when `CONFIG_ENABLE_LOADER=ON`. |

---

## 2. Kernel Configuration Parameters (`CONFIG_*`)

All parameters live in `include/kernel/internal/kernel_config.h` with `#ifndef` defaults and are passed to `modos_hal`, `modos_kernel`, and `modos_drivers` via the `modos_config` interface target:

| Parameter | Default | Description |
| :--- | :--- | :--- |
| `CONFIG_TICK_HZ` | `100` | Preemptive SysTick interrupt frequency in Hz. |
| `CONFIG_MAX_TASKS` | `8` | Total TCB slots (`tasks[0]` idle task + `CONFIG_MAX_TASKS - 1` user tasks). Must be `>= 2`. |
| `CONFIG_TASK_STACK_SIZE` | `1024` | Per-user-task stack size in bytes. Must be a positive power of 2 for MPU/MMU alignment. |
| `CONFIG_IDLE_STACK_SIZE` | `256` | Idle task stack size in bytes (8-byte aligned). |
| `CONFIG_UART_IRQ_SAFE` | `1` (`ON`) | When `1`, wraps `hal_uart_puts()` and `uart_lm3s_write()` in `hal_irq_save()` / `hal_irq_restore()`. |
| `CONFIG_ENABLE_MPU` | `0` (`OFF`) | Enable hardware Memory Protection Unit support (mutually exclusive with `CONFIG_ENABLE_MMU`). |
| `CONFIG_ENABLE_MMU` | `0` (`OFF`) | Enable hardware Memory Management Unit support (mutually exclusive with `CONFIG_ENABLE_MPU`). |
| `CONFIG_ENABLE_LOADER` | `0` (`OFF`) | Enable standalone dynamic app/ELF loader mode (permits empty `MOD_APP_DIR`). |
| `CONFIG_TICKLESS_IDLE` | `0` (`OFF`) | Enable tickless idle mode in future scheduler stages. |

---

## 3. Configure-Time & Compile-Time Safety Guards

`modOS` rejects invalid module and configuration combinations early rather than failing silently at runtime:

### CMake Configure-Time Guards (`CMakeLists.txt`)
- **`CONFIG_ENABLE_MPU AND CONFIG_ENABLE_MMU`:** Fails with `FATAL_ERROR` because MPU and MMU protection models are mutually exclusive.
- **`MOD_KERNEL STREQUAL "rtos"` without a valid scheduler:** Fails with `FATAL_ERROR` if `_MOD_SCHEDULER_SRC` is empty or does not exist on disk (e.g., `-DMOD_KERNEL=rtos -DMOD_SCHEDULER=none`).
- **`Invalid MOD_KERNEL`:** Fails with `FATAL_ERROR` for any value other than `rtos` or `none`.
- **`NOT MOD_APP_DIR AND NOT CONFIG_ENABLE_LOADER`:** Fails with `FATAL_ERROR` because no application `main()` or dynamic loader entry exists.

### C Preprocessor Compile-Time Guards (`include/kernel/internal/config_check.h`)
Included by `kernel/boot/boot_rtos.c`, `kernel/boot/boot_baremetal.c`, and `kernel/sched/sched_rr.c`:
- `#if CONFIG_ENABLE_MPU && CONFIG_ENABLE_MMU` -> `#error`
- `#if CONFIG_MAX_TASKS < 2` -> `#error` (must accommodate idle task + at least 1 user task)
- `#if (CONFIG_TASK_STACK_SIZE <= 0) || ((CONFIG_TASK_STACK_SIZE & (CONFIG_TASK_STACK_SIZE - 1)) != 0)` -> `#error` (requires positive power-of-2 stack size)

---

## 4. Common Build Recipes

```bash
# Default RTOS build (LM3S6965EVB, round-robin scheduler, 2-task UART example)
cmake -B build
cmake --build build

# Bare-metal mode (MOD_KERNEL=none, no scheduler compiled)
cmake -B build_bm -DMOD_KERNEL=none -DMOD_APP_DIR=examples/02_baremetal_uart
cmake --build build_bm

# Driverless build (omits modos_drivers; os_puts falls back to hal_uart_puts)
cmake -B build_nodrv -DMOD_DRIVER_SRCS=""
cmake --build build_nodrv

# Custom out-of-tree scheduler
cmake -B build_custom -DMOD_SCHEDULER_SRC=/path/to/my_sched.c
cmake --build build_custom

# Loader-only kernel build (weak main() resolves to NULL)
cmake -B build_loader -DMOD_APP_DIR="" -DCONFIG_ENABLE_LOADER=ON
cmake --build build_loader
```
