# Layer 0 Architecture Module (modos_arch)
#
# Strict Layer 0 boundary: Compiles CRT0, vector table startup, and assembly
# context-switch primitives with access ONLY to Layer 0 contracts and hardware
# headers. ZERO upward includes from hal/, kernel/, drivers/, or examples/.

add_library(modos_arch STATIC
    "${_MOD_CRT_SRC}"
    "${_MOD_ARCH_DIR}/startup.c"
    "${_MOD_ARCH_DIR}/context.s"
)

target_include_directories(modos_arch PRIVATE
    "${_MOD_INC_ROOT}/arch"
    "${_MOD_ARCH_DIR}"
    "${_MOD_SOC_DIR}"
    "${_MOD_BOARD_DIR}"
)
