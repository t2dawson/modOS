# Writing a modOS Module

Because `modOS` separates permanent interfaces (`include/`) from swappable implementations, you can add new schedulers, Layer 3 drivers, and standalone applications without editing core OS files.

---

## 1. Writing & Plugging In a Custom Scheduler

Any scheduler module implements the Layer 2 scheduling contract in `include/kernel/internal/sched.h` and the public task creation API in `include/kernel/public/task.h`:

- `void sched_init(void);`
- `int sched_create_task(hal_task_entry_t entry);`
- `void sched_tick(void);`
- `__attribute__((noreturn)) void sched_start(uint32_t tick_hz);`
- `int os_task_create(os_task_fn_t entry);`
- Global TCB pointers `tcb_t *volatile current_tcb;` and `tcb_t *volatile next_tcb;` (with `uintptr_t *sp;` at offset 0 of `tcb_t`).

### Example: `my_sched.c` (out-of-tree or under `kernel/sched/`)

```c
#include <stddef.h>
#include <stdint.h>

#include "hal/hal_cpu.h"
#include "kernel/internal/config_check.h"
#include "kernel/internal/sched.h"
#include "kernel/public/task.h"

tcb_t *volatile current_tcb;
tcb_t *volatile next_tcb;

static tcb_t tasks[CONFIG_MAX_TASKS];
static uint8_t idle_stack[CONFIG_IDLE_STACK_SIZE] __attribute__((aligned(8)));
static uint8_t task_stacks[CONFIG_MAX_TASKS - 1][CONFIG_TASK_STACK_SIZE]
    __attribute__((aligned(CONFIG_TASK_STACK_SIZE)));

static void idle_task(void) {
    for (;;) {
        hal_cpu_idle();
    }
}

static void task_exit(void) {
    hal_irq_state_t key = hal_irq_save();
    current_tcb->state = TASK_BLOCKED;
    sched_tick();
    hal_irq_restore(key);
    for (;;) {
        hal_cpu_idle();
    }
}

void sched_init(void) {
    tasks[0].sp = hal_stack_init(
        (uintptr_t *)(idle_stack + sizeof(idle_stack)), idle_task, task_exit);
    tasks[0].id = 0U;
    tasks[0].state = TASK_READY;
    current_tcb = &tasks[0];
    next_tcb = current_tcb;
}

int sched_create_task(hal_task_entry_t entry) {
    if (entry == NULL) {
        return -1;
    }
    for (uint32_t i = 1U; i < CONFIG_MAX_TASKS; ++i) {
        if (tasks[i].state == TASK_UNUSED) {
            uint8_t *stack = task_stacks[i - 1U];
            tasks[i].mem.stack_base = (uintptr_t)stack;
            tasks[i].mem.stack_size = CONFIG_TASK_STACK_SIZE;
            tasks[i].mem.page_table_root = 0U;
            tasks[i].sp = hal_stack_init(
                (uintptr_t *)(stack + CONFIG_TASK_STACK_SIZE), entry, task_exit);
            tasks[i].id = (uint8_t)i;
            tasks[i].state = TASK_READY;
            return (int)i;
        }
    }
    return -1;
}

int os_task_create(os_task_fn_t entry) {
    return sched_create_task((hal_task_entry_t)entry);
}

void sched_tick(void) {
    /* Insert your custom task-selection policy here (e.g., priority/EDF). */
    for (uint32_t i = 1U; i < CONFIG_MAX_TASKS; ++i) {
        if (tasks[i].state == TASK_READY) {
            next_tcb = &tasks[i];
            break;
        }
    }
    if (next_tcb != current_tcb) {
        hal_mem_switch(&next_tcb->mem);
        hal_trigger_context_switch();
    }
}

__attribute__((noreturn)) void sched_start(uint32_t tick_hz) {
    (void)hal_irq_save();
    /* Pick first ready user task if available, else idle. */
    for (uint32_t i = 1U; i < CONFIG_MAX_TASKS; ++i) {
        if (tasks[i].state == TASK_READY) {
            current_tcb = &tasks[i];
            break;
        }
    }
    next_tcb = current_tcb;
    hal_cpu_init();
    hal_mem_switch(&current_tcb->mem);
    hal_timer_init(tick_hz, sched_tick);
    hal_start_first_task();
}
```

Build with your scheduler without editing any `modOS` file:

```bash
cmake -B build -DMOD_SCHEDULER_SRC=/absolute/path/to/my_sched.c
cmake --build build
```

---

## 2. Writing & Auto-Registering a Layer 3 Driver

Layer 3 drivers register a `k_device_t` struct via `k_dev_register()` inside a `MOD_INIT_DRIVER()` callback (see `drivers/uart_lm3s.c` for a live example).

```c
#include <stddef.h>

#include "hal/hal_uart.h"
#include "kernel/internal/device.h"
#include "kernel/internal/module.h"

static int my_dev_hw_init(void) {
    /* Initialize hardware via Layer 1 HAL primitives. */
    return 0;
}

static int my_dev_write(const void *buf, size_t len) {
    if (buf == NULL) {
        return -1;
    }
    const char *p = (const char *)buf;
    for (size_t i = 0U; i < len; ++i) {
        hal_uart_putc(p[i]);
    }
    return (int)len;
}

static const k_device_t my_device = {
    .name  = "my_dev0",
    .init  = my_dev_hw_init,
    .write = my_dev_write,
};

static void my_driver_register(void) {
    (void)k_dev_register(&my_device);
}

/* Automatically invoked during kernel_boot() in .mod_init.2 priority order. */
MOD_INIT_DRIVER(my_driver_register);
```

Compile your driver alongside existing drivers via `MOD_DRIVER_SRCS`:

```bash
cmake -B build -DMOD_DRIVER_SRCS="drivers/uart_lm3s.c;/absolute/path/to/my_driver.c"
cmake --build build
```

---

## 3. Creating a Standalone User Application

Layer 4 applications live in their own directory (inside `examples/` or anywhere outside the `modOS` tree) and are restricted at compile time to `include/kernel/public/` via `modos_public_api`.

### Directory Layout

```text
my_app/
├── CMakeLists.txt
└── main.c
```

### `my_app/CMakeLists.txt`

```cmake
add_library(modos_app STATIC
    main.c
)

target_link_libraries(modos_app PRIVATE modos_public_api)
```

### `my_app/main.c`

```c
#include "kernel/public/io.h"
#include "kernel/public/task.h"

static void worker_task(void) {
    for (;;) {
        os_puts("Hello from standalone modOS app!\n");
        for (volatile unsigned int i = 0U; i < 1000000U; ++i) {
        }
    }
}

int main(void) {
    if (os_task_create(worker_task) < 0) {
        os_puts("Task creation failed\n");
        return -1;
    }
    return 0;
}
```

Configure and build with `-DMOD_APP_DIR=/absolute/path/to/my_app`:

```bash
cmake -B build -DMOD_APP_DIR=/absolute/path/to/my_app
cmake --build build
```
