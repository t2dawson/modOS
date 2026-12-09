# Layer 2 Kernel Module: Public Console Output Service (io)
#
# Implements include/kernel/public/io.h (os_puts), routing to registered "uart0"
# or falling back to Layer 1 hal_uart_puts() when no driver is present.

modos_define_kernel(
    NAME io
    SOURCES io.c
)
