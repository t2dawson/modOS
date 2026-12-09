# Layer 2 Kernel Module: Character Device Registry (device)
#
# Stores registered Layer 3 k_device_t descriptors for k_dev_find() lookup.

modos_define_kernel(
    NAME device
    SOURCES device.c
)
