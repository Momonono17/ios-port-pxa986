#include "a9mpcore.h"
#include "cpu.h"
#include "io.h"

void a9_scu_init(uintptr_t periphbase)
{
    uintptr_t scu = periphbase + 0x0000u;

    /* SCU control lives at PERIPHBASE + 0x0000 on the A9. */
    io_setbits32(scu, A9_SCU_CTRL, SCU_CTRL_ENABLE);
    cpu_barrier_dsb();
}

u32 a9_scu_cpu_count(uintptr_t periphbase)
{
    u32 status = io_read32_offset(periphbase, A9_SCU_CPU_STATUS);
    u32 n = 0;
    int i;

    for (i = 0; i < 4; i++) {
        if (status & (1u << i))
            n++;
    }
    return n;
}

void a9_ptimer_init(uintptr_t periphbase, u32 load, int autoreload, int irq)
{
    uintptr_t t = periphbase + 0x0600u;
    u32 ctrl = A9_TIMER_CTRL_ENABLE;

    if (autoreload)
        ctrl |= A9_TIMER_CTRL_AUTORELOAD;
    if (irq)
        ctrl |= A9_TIMER_CTRL_IRQ;

    io_write32_offset(t, A9_TIMER_CTRL, 0);
    io_write32_offset(t, A9_TIMER_LOAD, load);
    io_write32_offset(t, A9_TIMER_ISR, A9_TIMER_ISR_EVENT);
    io_write32_offset(t, A9_TIMER_CTRL, ctrl);
}

void a9_ptimer_stop(uintptr_t periphbase)
{
    io_write32_offset(periphbase + 0x0600u, A9_TIMER_CTRL, 0);
}

int a9_ptimer_expired(uintptr_t periphbase)
{
    return (io_read32_offset(periphbase + 0x0600u, A9_TIMER_ISR) &
            A9_TIMER_ISR_EVENT) != 0;
}

void a9_ptimer_clear(uintptr_t periphbase)
{
    io_write32_offset(periphbase + 0x0600u, A9_TIMER_ISR, A9_TIMER_ISR_EVENT);
}

void a9_gtimer_init(uintptr_t periphbase)
{
    /* Global timer control: enable, comparator off, increment every cycle. */
    io_write32_offset(periphbase, 0x0200u, 0x00000001u);
    io_write32_offset(periphbase, 0x0208u, 0x00000000u);
    io_write32_offset(periphbase, 0x020Cu, 0x00000000u);
}

u64 a9_gtimer_read(uintptr_t periphbase)
{
    u32 lo, hi, hi2;

    do {
        hi = io_read32_offset(periphbase, 0x0204u);
        lo = io_read32_offset(periphbase, 0x0200u);
        hi2 = io_read32_offset(periphbase, 0x0204u);
    } while (hi != hi2);

    return ((u64)hi << 32) | lo;
}
