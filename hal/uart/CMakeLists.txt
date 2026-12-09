# Layer 1 Granular HAL Module: Early-Boot / Panic Polled UART (hal_uart)
#
# Can be included or omitted independently in .conf files. When omitted,
# include/hal/hal_uart.h compiles as zero-overhead static inline pass-throughs.

modos_define_hal(
    NAME hal_uart
    SOURCES hal_uart.c
)
