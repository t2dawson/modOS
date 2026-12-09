# Layer 2 Kernel Module: RTOS Boot Entry (boot_rtos)
#
# Selected when MOD_KERNEL == "rtos"; initializes early HAL/scheduler, invokes
# weak main(), and starts preemptive scheduling. Strictly STATIC.

modos_define_kernel(
    NAME boot_rtos
    SOURCES boot_rtos.c
)
