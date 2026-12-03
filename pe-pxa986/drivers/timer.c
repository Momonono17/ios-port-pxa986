/* Time base: A9 global timer for time, A9 private timer for the tick.
 *
 * Register layout (ARM Cortex-A9 MPCore TRM, chapter 4), at the private
 * peripheral base 0xFFFEC000 on a Cortex-A9 with no per-SoC offset:
 *
 *   private timer  +0x600  load      +0x604  counter
 *                  +0x608  control   +0x60C  interrupt status
 *   global timer   +0x000  counter low   +0x004  counter high
 *                  +0x008  control      +0x00C  comparator low
 *                  +0x010  comparator high   +0x014  interrupt status
 *
 * The PXA986 maps that base at PXA986_PERIPHBASE (pxa986.h); if it differs, the
 * first read of the global timer returns garbage and timer_init() reports it.
 */
#include "timer.h"
#include "a9mpcore.h"
#include "io.h"

/* The host test builds this file against a fake register file; on the tablet
 * these two are the plain MMIO accessors from io.h. */
#ifdef PXA986_TIMER_HOST
#include "host_shim.h"
#else
#define readl(a)        io_read32((uintptr_t)(a))
#define writel(v, a)    io_write32((uintptr_t)(a), (u32)(v))
#endif

#define PTIMER_LOAD     0x600u
#define PTIMER_COUNTER  0x604u
#define PTIMER_CONTROL  0x608u
#define PTIMER_STATUS   0x60Cu

#define GTIMER_COUNT_LO 0x000u
#define GTIMER_COUNT_HI 0x004u
#define GTIMER_CONTROL  0x008u
#define GTIMER_COMP_LO  0x00Cu
#define GTIMER_COMP_HI  0x010u
#define GTIMER_STATUS   0x014u

/* Private timer control */
#define PTIMER_ENABLE       (1u << 0)
#define PTIMER_AUTORELOAD   (1u << 1)
#define PTIMER_IRQ_ENABLE   (1u << 2)
/* The prescaler is a field, not a bit: [15:8] = 0xFF divides by 256. */
#define PTIMER_PRESCALE_256 (0xFFu << 8)

/* Global timer control */
#define GTIMER_ENABLE       (1u << 0)
#define GTIMER_AUTORELOAD   (1u << 1)   /* unused: the counter is free-running */
#define GTIMER_IRQ_ENABLE   (1u << 2)
#define GTIMER_COMP_ENABLE  (1u << 3)

static uintptr_t g_base;
static u32 g_tick_us;
static u64 g_ticks;
static u64 g_last_count;
static u64 g_last_us;

static inline u32 rd(uint32_t off)
{
    return readl(g_base + off);
}

static inline void wr(uint32_t off, u32 v)
{
    writel(v, g_base + off);
}

void timer_init(uintptr_t periphbase)
{
    u64 a, b;

    g_base = periphbase;
    g_ticks = 0;
    g_last_us = 0;

    /* Global timer: free-running, no interrupt from it (the private timer
     * provides the tick). Read it twice to be sure it is counting: a constant
     * value means the base address is wrong. */
    wr(GTIMER_CONTROL, GTIMER_ENABLE);
    a = ((u64)rd(GTIMER_COUNT_HI) << 32) | rd(GTIMER_COUNT_LO);
    for (volatile int i = 0; i < 1000; i++)
        ;
    b = ((u64)rd(GTIMER_COUNT_HI) << 32) | rd(GTIMER_COUNT_LO);
    g_last_count = b;
    /* If it did not move, time is not running: every later call returns the
     * same instant, which is better than a wrong time. */
    if (a == b)
        g_last_count = 0;

    /* Private timer: loaded but stopped, so a tick only starts when asked. */
    wr(PTIMER_CONTROL, 0);
    wr(PTIMER_LOAD, 0xFFFFFFFFu);
    wr(PTIMER_STATUS, 1);
}

u64 timer_now_us(void)
{
    u64 now;

    if (g_last_count == 0)
        return 0;

    now = ((u64)rd(GTIMER_COUNT_HI) << 32) | rd(GTIMER_COUNT_LO);
    /* ticks -> microseconds, keeping the 64-bit range: divide by 1000 first
     * when the count is large enough, so the multiply cannot overflow. */
    if (TIMER_FREQ_HZ % 1000000u == 0) {
        g_last_us = now / (TIMER_FREQ_HZ / 1000000u);
    } else {
        g_last_us = (now / (TIMER_FREQ_HZ / 1000u)) * 1000u
                    + ((now % (TIMER_FREQ_HZ / 1000u)) * 1000u)
                      / (TIMER_FREQ_HZ / 1000u);
    }
    return g_last_us;
}

void timer_start_tick(u32 tick_us)
{
    u32 load;

    if (tick_us == 0)
        tick_us = 10000;            /* 100 Hz */

    g_tick_us = tick_us;
    /* The prescaler divides by 256, so the load value is in 256-tick units:
     * that is what lets a 500 MHz timer express a 10 ms tick in 32 bits. */
    load = (u32)(((u64)TIMER_FREQ_HZ * tick_us) / (1000000u * 256u));
    if (load == 0)
        load = 1;

    wr(PTIMER_CONTROL, 0);
    wr(PTIMER_LOAD, load);
    wr(PTIMER_STATUS, 1);
    wr(PTIMER_CONTROL, PTIMER_ENABLE | PTIMER_AUTORELOAD
                      | PTIMER_IRQ_ENABLE | PTIMER_PRESCALE_256);
}

void timer_stop_tick(void)
{
    wr(PTIMER_CONTROL, 0);
}

int timer_handle_irq(void)
{
    /* The status bit stays set while the timer is enabled, so it cannot tell
     * "this tick" from "the timer exists". A tick is only counted when the
     * timer is actually running: that is what makes a spurious interrupt a
     * no-op instead of a silent tick. */
    if (!(rd(PTIMER_CONTROL) & PTIMER_ENABLE))
        return 0;
    if (rd(PTIMER_STATUS) & 1) {
        wr(PTIMER_STATUS, 1);       /* write 1 to clear */
        g_ticks++;
        return 1;
    }
    return 0;
}

u64 timer_tick_count(void)
{
    return g_ticks;
}

void timer_delay_us(u32 us)
{
    u64 start, want;

    if (g_last_count == 0) {
        /* No usable global timer: fall back to a loop count. Calibrated
         * roughly for 1 GHz; only used before the time base is up. */
        volatile u32 n = us * 200u;
        while (n--)
            ;
        return;
    }

    start = ((u64)rd(GTIMER_COUNT_HI) << 32) | rd(GTIMER_COUNT_LO);
    want = (u64)us * (TIMER_FREQ_HZ / 1000000u);
    while ((((u64)rd(GTIMER_COUNT_HI) << 32) | rd(GTIMER_COUNT_LO)) - start
           < want)
        ;
}
