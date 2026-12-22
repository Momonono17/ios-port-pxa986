/* A time base for the platform expert: one place that answers "what time is
 * it" and "wake me in N microseconds", built on what the SoC has.
 *
 * Two clocks, used for different jobs:
 *   - the A9 global timer, a free-running 64-bit counter shared by both cores:
 *     it is the monotonic time base (it never stops, never reloads);
 *   - the A9 private timer, one per core, auto-reloading: it is the tick that
 *     interrupts us, which XNU turns into its scheduler clock.
 *
 * The PXA986 also has the Marvell timers (see icu.c), but they sit behind the
 * ICU and are more machinery than this needs; the A9 pair is enough for a
 * working time base and is the same hardware XNU expects on an A9.
 *
 * Verification status: never run on the tablet. The register layout is the
 * ARM Cortex-A9 MPCore TRM, which is public and exact.
 */
#ifndef PXA986_TIMER_H
#define PXA986_TIMER_H

#include "types.h"

/* Frequency of the two timers, in Hz. The A9 timers run at half the CPU clock
 * on this SoC (PERIPHCLK = CPUCLK / 2); 1 GHz CPU gives 500 MHz timers, which
 * is what this assumes until it can be measured against a known interval. */
#define TIMER_FREQ_HZ      500000000u
#define TIMER_US_PER_TICK  (1000000u / (TIMER_FREQ_HZ / 1000000u))

/* Set up both timers and the interrupt that the private timer raises. */
void timer_init(uintptr_t periphbase);

/* Monotonic time: microseconds since timer_init(), never going backwards. */
u64  timer_now_us(void);

/* The tick: the private timer interrupts every tick_us microseconds. */
void timer_start_tick(u32 tick_us);
void timer_stop_tick(void);

/* Called from the interrupt path when the private timer fires. Returns 1 if
 * this timer caused the interrupt (so the caller can ack the GIC either way). */
int  timer_handle_irq(void);

/* How many ticks have fired since timer_start_tick(). */
u64  timer_tick_count(void);

/* Busy-wait, in microseconds, on the global timer. Works before interrupts. */
void timer_delay_us(u32 us);

#endif
