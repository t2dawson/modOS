# Layer 0 C Runtime Startup Module (crt0)
#
# Kept separate from Reset_Handler/startup.c to support future non-XIP
# RAM-loaded targets. Strictly STATIC.

modos_define_crt(
    NAME crt0
    SOURCES crt0.c
)
