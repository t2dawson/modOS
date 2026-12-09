# Layer 3 Device Driver Module: LM3S6965 UART0 (uart_lm3s)
#
# Deployment mode (STATIC vs DYNAMIC) is controlled strictly by .conf via
# modos_add_static_driver() or modos_add_dynamic_driver(). Defaults ALLOW_DYNAMIC TRUE.

modos_define_driver(
    NAME uart_lm3s
    SOURCES uart_lm3s.c
)
