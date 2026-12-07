# Layer 2 Kernel Core Module (modos_kernel)
#
# Layer 2 boundary: Compiles the active boot module (rtos or baremetal),
# device registry, public I/O service, and optional scheduler module. Uses
# Layer 2 internal/public contracts, Layer 1 HAL contracts, and board config;
# never depends on arch/, soc/, drivers/, or examples/.

set(_MOD_KERNEL_SRCS
    "${_MOD_BOOT_SRC}"
    "${CMAKE_CURRENT_SOURCE_DIR}/device.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/io.c"
)

if(_MOD_SCHEDULER_SRC)
    list(APPEND _MOD_KERNEL_SRCS "${_MOD_SCHEDULER_SRC}")
endif()

add_library(modos_kernel STATIC ${_MOD_KERNEL_SRCS})

target_include_directories(modos_kernel PRIVATE
    "${_MOD_INC_ROOT}/kernel_internal"
    "${_MOD_INC_ROOT}/kernel_public"
    "${_MOD_INC_ROOT}/hal"
    "${_MOD_BOARD_DIR}"
)

target_link_libraries(modos_kernel PRIVATE modos_config)
