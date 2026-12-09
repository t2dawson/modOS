# Layer 1 Granular HAL Module: Memory Protection & Domains (hal_mem)
#
# Can be included or omitted independently in .conf files. When omitted,
# include/hal/hal_mem.h compiles as zero-overhead static inline pass-throughs.

modos_define_hal(
    NAME hal_mem
    SOURCES hal_mem.c
)
