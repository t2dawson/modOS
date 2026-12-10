#ifndef HAL_TIMER_H
#define HAL_TIMER_H

/*
 * Capability: PROVIDES_EXCLUSIVE HAL_TIMER
 *
 * Layer 1 Hardware Abstraction Contract: Portable System & Tickless Timer.
 *
 * Visibility: Layer 1 (hal/), Layer 2 (kernel/), and Layer 3 (drivers/).
 * Layer 4 applications must never include this header directly.
 *
 * Capability-gated removability (MOD_HAS_HAL_TIMER):
 *   - When an exclusive HAL_TIMER module is active (`MOD_HAS_HAL_TIMER == 1`),
 *     emits extern declarations for periodic and Stage 3 tickless timer hooks.
 *   - When omitted (`MOD_HAS_HAL_TIMER == 0`), expands to zero-overhead
 *     `static inline` pass-throughs directly to Layer 0 `__arch_timer_*`
 *     primitives using `BOARD_SYSCLK_HZ` / `CONFIG_SYS_TICK_HZ`.
 */

#include <stdint.h>

#include "modos_autoconf.h"

#if defined(MOD_HAS_HAL_TIMER) && MOD_HAS_HAL_TIMER

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*hal_timer_cb_t)(void);

/* Configure periodic system tick timer at tick_hz invoking optional on_tick. */
void hal_timer_init(uint32_t tick_hz, hal_timer_cb_t on_tick);

/* Stage 3 tickless-idle hook: arm next timer interrupt after `ticks` ticks. */
void hal_timer_oneshot(uint32_t ticks);

/* Stage 3 tickless-idle hook: ticks elapsed since current timer interval began. */
uint32_t hal_timer_elapsed_ticks(void);

#ifdef __cplusplus
}
#endif

#else /* Granular pass-through: HAL_TIMER omitted -> inline to __arch_timer_*. */

#include "_passthru/arch/arch_cpu.h"
#include "_passthru/board/board_config.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*hal_timer_cb_t)(void);

static inline void hal_timer_init(uint32_t tick_hz, hal_timer_cb_t on_tick)
{
	if (tick_hz == 0U) {
		return;
	}

	uint32_t cycles = (uint32_t)BOARD_SYSCLK_HZ / tick_hz;
	uint32_t reload = (cycles == 0U) ? 0U : (cycles - 1U);
	if (reload > ARCH_TIMER_MAX_RELOAD) {
		reload = ARCH_TIMER_MAX_RELOAD;
	}

	__arch_timer_start(reload, on_tick);
}

static inline void hal_timer_oneshot(uint32_t ticks)
{
	if (ticks == 0U) {
		return;
	}

	/* 64-bit multiply avoids intermediate overflow with zero libgcc calls. */
	uint32_t cycles_per_tick =
		(uint32_t)BOARD_SYSCLK_HZ / (uint32_t)CONFIG_SYS_TICK_HZ;
	uint64_t total_cycles = (uint64_t)ticks * (uint64_t)cycles_per_tick;
	if (total_cycles == 0ULL) {
		total_cycles = 1ULL;
	}

	uint32_t reload = (total_cycles > (uint64_t)ARCH_TIMER_MAX_RELOAD)
	                  ? (uint32_t)ARCH_TIMER_MAX_RELOAD
	                  : (uint32_t)(total_cycles - 1ULL);
	__arch_timer_oneshot(reload);
}

static inline uint32_t hal_timer_elapsed_ticks(void)
{
	uint32_t cycles_per_tick =
		(uint32_t)BOARD_SYSCLK_HZ / (uint32_t)CONFIG_SYS_TICK_HZ;
	if (cycles_per_tick == 0U) {
		return 0U;
	}

	return __arch_timer_elapsed_cycles() / cycles_per_tick;
}

#ifdef __cplusplus
}
#endif

#endif /* MOD_HAS_HAL_TIMER */

#endif /* HAL_TIMER_H */
