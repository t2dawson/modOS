# Layer 2 Kernel Module: Bare-Metal Boot Entry (boot_baremetal)
#
# Selected when MOD_KERNEL == "baremetal"; runs HAL init and weak main()
# without a scheduler, idling in hal_cpu_idle() upon return. Strictly STATIC.

modos_define_kernel(
    NAME boot_baremetal
    SOURCES boot_baremetal.c
)
