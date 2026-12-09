# Layer 2 Kernel Module: Preemptive Round-Robin Scheduler (sched_rr)
#
# Implements include/kernel/internal/sched.h and include/kernel/public/task.h
# using zero-overhead MOD_FUNC_IMPL symbol aliasing. Strictly STATIC.

modos_define_kernel(
    NAME sched_rr
    SOURCES sched_rr.c
)
