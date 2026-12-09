# Layer 1 Granular HAL Module: CPU, Timer & IRQ Primitives (hal_cpu)
#
# Can be included or omitted independently in .conf files. When omitted,
# include/hal/hal_cpu.h compiles as zero-overhead static inline pass-throughs.

modos_define_hal(
    NAME hal_cpu
    SOURCES hal_cpu.c
)
