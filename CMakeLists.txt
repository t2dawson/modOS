cmake_minimum_required(VERSION 3.16)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Bare-metal cross-compilation defaults; toolchain files may override these.
set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)
if(NOT CMAKE_C_COMPILER)
    set(CMAKE_C_COMPILER arm-none-eabi-gcc)
endif()
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

project(modOS C ASM)

# -----------------------------------------------------------------------------
# 1. Swappable Module Selection & Out-of-Tree Path Overrides
# -----------------------------------------------------------------------------
set(TARGET_BOARD "lm3s6965evb" CACHE STRING "Target board name under boards/")
set(MOD_BOARD_DIR "" CACHE PATH "Override board module directory")
if(NOT MOD_BOARD_DIR)
    set(_MOD_BOARD_DIR "${CMAKE_SOURCE_DIR}/boards/${TARGET_BOARD}")
else()
    set(_MOD_BOARD_DIR "${MOD_BOARD_DIR}")
endif()

if(NOT EXISTS "${_MOD_BOARD_DIR}/board.cmake")
    message(FATAL_ERROR "Board module missing board.cmake: '${_MOD_BOARD_DIR}'")
endif()
# Board module sets default TARGET_ARCH, TARGET_SOC, and CPU_FLAGS.
include("${_MOD_BOARD_DIR}/board.cmake")

set(MOD_ARCH_DIR "" CACHE PATH "Override Layer 0 architecture directory")
if(NOT MOD_ARCH_DIR)
    set(_MOD_ARCH_DIR "${CMAKE_SOURCE_DIR}/arch/${TARGET_ARCH}")
else()
    set(_MOD_ARCH_DIR "${MOD_ARCH_DIR}")
endif()

set(MOD_SOC_DIR "" CACHE PATH "Override Layer 0 SoC directory")
if(NOT MOD_SOC_DIR)
    set(_MOD_SOC_DIR "${CMAKE_SOURCE_DIR}/soc/${TARGET_SOC}")
else()
    set(_MOD_SOC_DIR "${MOD_SOC_DIR}")
endif()

set(MOD_CRT_SRC "" CACHE FILEPATH "Override C runtime startup source file")
if(NOT MOD_CRT_SRC)
    set(_MOD_CRT_SRC "${CMAKE_SOURCE_DIR}/arch/common/crt0.c")
else()
    set(_MOD_CRT_SRC "${MOD_CRT_SRC}")
endif()

set(MOD_HAL_DIR "" CACHE PATH "Override Layer 1 HAL implementation directory")
if(NOT MOD_HAL_DIR)
    set(_MOD_HAL_DIR "${CMAKE_SOURCE_DIR}/hal")
else()
    set(_MOD_HAL_DIR "${MOD_HAL_DIR}")
endif()

set(MOD_KERNEL "rtos" CACHE STRING "Kernel execution mode: 'rtos' or 'none'")
set_property(CACHE MOD_KERNEL PROPERTY STRINGS "rtos" "none")

set(MOD_BOOT_SRC "" CACHE FILEPATH "Override Layer 2 boot module source file")
if(NOT MOD_BOOT_SRC)
    if(MOD_KERNEL STREQUAL "rtos")
        set(_MOD_BOOT_SRC "${CMAKE_SOURCE_DIR}/kernel/boot/boot_rtos.c")
    elseif(MOD_KERNEL STREQUAL "none")
        set(_MOD_BOOT_SRC "${CMAKE_SOURCE_DIR}/kernel/boot/boot_baremetal.c")
    else()
        message(FATAL_ERROR "Invalid MOD_KERNEL='${MOD_KERNEL}'. Must be 'rtos' or 'none'.")
    endif()
else()
    set(_MOD_BOOT_SRC "${MOD_BOOT_SRC}")
endif()

set(MOD_SCHEDULER "rr" CACHE STRING "Scheduler module name under kernel/sched/ (or 'none')")
set(MOD_SCHEDULER_SRC "" CACHE FILEPATH "Override scheduler module source file")
if(MOD_KERNEL STREQUAL "rtos")
    if(MOD_SCHEDULER_SRC)
        set(_MOD_SCHEDULER_SRC "${MOD_SCHEDULER_SRC}")
    elseif(MOD_SCHEDULER AND NOT MOD_SCHEDULER STREQUAL "none")
        set(_MOD_SCHEDULER_SRC "${CMAKE_SOURCE_DIR}/kernel/sched/sched_${MOD_SCHEDULER}.c")
    else()
        set(_MOD_SCHEDULER_SRC "")
    endif()
else()
    set(_MOD_SCHEDULER_SRC "")
endif()

set(MOD_DRIVER_SRCS "${CMAKE_SOURCE_DIR}/drivers/uart_lm3s.c"
    CACHE STRING "Semicolon-separated list of Layer 3 driver source files")
set(MOD_APP_DIR "${CMAKE_SOURCE_DIR}/examples/01_uart_multitask"
    CACHE PATH "Path to Layer 4 application module directory (empty if loader-only)")

# -----------------------------------------------------------------------------
# 2. Kernel Configuration Parameters & Configure-Time Compatibility Guards
# -----------------------------------------------------------------------------
set(CONFIG_TICK_HZ 100 CACHE STRING "System tick frequency in Hz")
set(CONFIG_MAX_TASKS 8 CACHE STRING "Maximum number of tasks, including idle")
set(CONFIG_TASK_STACK_SIZE 1024 CACHE STRING "User task stack size in bytes (power of 2)")
set(CONFIG_IDLE_STACK_SIZE 256 CACHE STRING "Idle task stack size in bytes")
set(CONFIG_UART_IRQ_SAFE 1 CACHE BOOL "Serialize UART output with IRQ lock")
set(CONFIG_ENABLE_MPU 0 CACHE BOOL "Enable hardware MPU support")
set(CONFIG_ENABLE_MMU 0 CACHE BOOL "Enable hardware MMU support")
set(CONFIG_ENABLE_LOADER 0 CACHE BOOL "Enable dynamic ELF/app loader support")
set(CONFIG_TICKLESS_IDLE 0 CACHE BOOL "Enable tickless idle support")

if(CONFIG_ENABLE_MPU AND CONFIG_ENABLE_MMU)
    message(FATAL_ERROR
        "Invalid configuration: CONFIG_ENABLE_MPU and CONFIG_ENABLE_MMU cannot both be enabled.")
endif()

if(MOD_KERNEL STREQUAL "rtos")
    if(NOT _MOD_SCHEDULER_SRC OR NOT EXISTS "${_MOD_SCHEDULER_SRC}")
        message(FATAL_ERROR
            "Invalid configuration: MOD_KERNEL=rtos requires a valid scheduler module (got '${_MOD_SCHEDULER_SRC}').")
    endif()
elseif(NOT MOD_KERNEL STREQUAL "none")
    message(FATAL_ERROR "Invalid MOD_KERNEL='${MOD_KERNEL}'. Must be 'rtos' or 'none'.")
endif()

if(NOT MOD_APP_DIR AND NOT CONFIG_ENABLE_LOADER)
    message(FATAL_ERROR
        "Invalid configuration: MOD_APP_DIR is empty and CONFIG_ENABLE_LOADER is OFF (no application entry).")
endif()

# -----------------------------------------------------------------------------
# 3. Compiler Flags & Shared Config Interface
# -----------------------------------------------------------------------------
set(CMAKE_C_FLAGS "${CPU_FLAGS} -Wall -Wextra -ffreestanding -nostdlib -g -O0")
set(CMAKE_ASM_FLAGS "${CPU_FLAGS} -g")
set(CMAKE_EXE_LINKER_FLAGS
    "${CPU_FLAGS} -nostdlib -T ${_MOD_BOARD_DIR}/linker.ld")

add_library(modos_config INTERFACE)
target_compile_definitions(modos_config INTERFACE
    CONFIG_TICK_HZ=${CONFIG_TICK_HZ}
    CONFIG_MAX_TASKS=${CONFIG_MAX_TASKS}
    CONFIG_TASK_STACK_SIZE=${CONFIG_TASK_STACK_SIZE}
    CONFIG_IDLE_STACK_SIZE=${CONFIG_IDLE_STACK_SIZE}
    CONFIG_UART_IRQ_SAFE=$<BOOL:${CONFIG_UART_IRQ_SAFE}>
    CONFIG_ENABLE_MPU=$<BOOL:${CONFIG_ENABLE_MPU}>
    CONFIG_ENABLE_MMU=$<BOOL:${CONFIG_ENABLE_MMU}>
    CONFIG_ENABLE_LOADER=$<BOOL:${CONFIG_ENABLE_LOADER}>
    CONFIG_TICKLESS_IDLE=$<BOOL:${CONFIG_TICKLESS_IDLE}>
)

# -----------------------------------------------------------------------------
# 4. Strict Per-Layer Include Staging
#    Each module layer sees ONLY its permitted contract subdirectories under
#    include/, enforcing layer boundaries at compile time.
# -----------------------------------------------------------------------------
set(_MOD_INC_ROOT "${CMAKE_BINARY_DIR}/modos_inc")
file(MAKE_DIRECTORY "${_MOD_INC_ROOT}/arch")
file(MAKE_DIRECTORY "${_MOD_INC_ROOT}/hal")
file(MAKE_DIRECTORY "${_MOD_INC_ROOT}/kernel_internal/kernel")
file(MAKE_DIRECTORY "${_MOD_INC_ROOT}/kernel_public/kernel")

file(CREATE_LINK "${CMAKE_SOURCE_DIR}/include/arch"
    "${_MOD_INC_ROOT}/arch/arch" SYMBOLIC)
file(CREATE_LINK "${CMAKE_SOURCE_DIR}/include/hal"
    "${_MOD_INC_ROOT}/hal/hal" SYMBOLIC)
file(CREATE_LINK "${CMAKE_SOURCE_DIR}/include/kernel/internal"
    "${_MOD_INC_ROOT}/kernel_internal/kernel/internal" SYMBOLIC)
file(CREATE_LINK "${CMAKE_SOURCE_DIR}/include/kernel/public"
    "${_MOD_INC_ROOT}/kernel_public/kernel/public" SYMBOLIC)

set(MODOS_PUBLIC_INCLUDE_DIR "${_MOD_INC_ROOT}/kernel_public")
add_library(modos_public_api INTERFACE)
target_include_directories(modos_public_api INTERFACE "${MODOS_PUBLIC_INCLUDE_DIR}")

# -----------------------------------------------------------------------------
# 5. Delegate Layer Library Creation (Layer 0 -> Layer 4)
# -----------------------------------------------------------------------------
add_subdirectory(arch)
add_subdirectory(hal)
add_subdirectory(kernel)
add_subdirectory(drivers)

if(MOD_APP_DIR)
    add_subdirectory("${MOD_APP_DIR}" app_build)
endif()

# -----------------------------------------------------------------------------
# 6. Final Firmware Image (kernel.elf)
#    --whole-archive preserves unreferenced .mod_init.*, .isr_vector, and weak
#    main() overrides so linker SORT(.mod_init.*) gathers all modules cleanly.
# -----------------------------------------------------------------------------
set(_MOD_LINK_STUB "${CMAKE_BINARY_DIR}/modos_link_stub.c")
file(WRITE "${_MOD_LINK_STUB}" "typedef int modos_link_stub_t;\n")

add_executable(kernel.elf "${_MOD_LINK_STUB}")

target_link_libraries(kernel.elf PRIVATE
    -Wl,--whole-archive
    $<$<TARGET_EXISTS:modos_drivers>:modos_drivers>
    modos_kernel
    modos_arch
    $<$<TARGET_EXISTS:modos_app>:modos_app>
    -Wl,--no-whole-archive
    modos_hal
)
