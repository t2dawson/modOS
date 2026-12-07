# Board module defaults for TI LM3S6965EVB (Cortex-M3 / QEMU lm3s6965evb).
# Overridable via -DTARGET_ARCH=..., -DTARGET_SOC=..., -DCPU_FLAGS=...
set(TARGET_ARCH "arm-cm3" CACHE STRING "Target CPU architecture")
set(TARGET_SOC "lm3s6965" CACHE STRING "Target SoC")
set(CPU_FLAGS "-mcpu=cortex-m3 -mthumb" CACHE STRING "Target CPU compiler and linker flags")
