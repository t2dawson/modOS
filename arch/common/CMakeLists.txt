# Layer 0 Runtime Startup Module (runtime)
#
# Language-agnostic runtime module (implementable in Assembly, C, C++20, or Rust).
# Kept separate from Reset_Handler/startup.c to support future non-XIP RAM-loaded
# targets. Strictly STATIC.

modos_define_runtime(
    NAME runtime
    SOURCES runtime.c
)
