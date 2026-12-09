#ifndef KERNEL_PUBLIC_TIME_H
#define KERNEL_PUBLIC_TIME_H

#include <stdint.h>

#include "modos_autoconf.h"

/*
 * Public Kernel API: Time & Sleep Services.
 *
 * Visibility: Layer 3 Drivers and Layer 4 User Applications (modos_app).
 *
 * mod_tick_t scales to 64-bit when CONFIG_64BIT_TICKS=1 (avoiding 32-bit tick
 * wrap-around on long-running systems) and stays 32-bit on compact MCUs.
 */
#if defined(CONFIG_64BIT_TICKS) && CONFIG_64BIT_TICKS
typedef uint64_t mod_tick_t;
#else
typedef uint32_t mod_tick_t;
#endif

/*
 * Stage 2 placeholders:
 *   void os_sleep_ms(uint32_t ms);
 *   mod_tick_t os_get_ticks(void);
 */

#endif /* KERNEL_PUBLIC_TIME_H */
