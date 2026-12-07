# Layer 1 Hardware Abstraction Layer Module (modos_hal)
#
# Strict Layer 1 boundary: Implements include/hal/ contracts using ONLY Layer 0
# arch/soc/board headers and compile-time CONFIG_* definitions. ZERO upward
# includes from kernel/, drivers/, or examples/.

add_library(modos_hal STATIC
    "${_MOD_HAL_DIR}/hal_cpu.c"
    "${_MOD_HAL_DIR}/hal_mem.c"
    "${_MOD_HAL_DIR}/hal_uart.c"
)

target_include_directories(modos_hal PRIVATE
    "${_MOD_INC_ROOT}/hal"
    "${_MOD_ARCH_DIR}"
    "${_MOD_SOC_DIR}"
    "${_MOD_BOARD_DIR}"
)

target_link_libraries(modos_hal PRIVATE modos_config)
