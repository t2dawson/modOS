#ifndef KERNEL_PUBLIC_IO_H
#define KERNEL_PUBLIC_IO_H

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Public Kernel API: Console & Character Output.
 *
 * Visibility: Layer 3 Drivers and Layer 4 User Applications (modos_app).
 * Applications use this stable public contract instead of calling Layer 1
 * HAL primitives directly, allowing output to route through registered devices.
 */
void os_puts(const char *s);

#ifdef __cplusplus
}
#endif
#endif /* KERNEL_PUBLIC_IO_H */
