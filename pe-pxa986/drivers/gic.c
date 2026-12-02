#include "gic.h"
#include "pxa986.h"
#include "io.h"
#include "cpu.h"

void gic_init(gic_t *g, uintptr_t dist_base, uintptr_t cpu_base)
{
    g->dist = dist_base;
    g->cpu = cpu_base;
    g->lines = gic_read_line_count(g);

    /* Distributor off, then default all SPIs to group 0, target CPU0,
     * priority 0xA0, level-triggered. */
    io_write32_offset(g->dist, GIC_DIST_CTRL, 0);
    io_write32_offset(g->dist, GIC_DIST_IPRIORITY, 0xA0A0A0A0u);
    io_write32_offset(g->dist, GIC_DIST_ITARGETS, 0x01010101u);
    io_write32_offset(g->dist, GIC_DIST_ICFG, 0x00000000u);
    io_write32_offset(g->dist, GIC_DIST_CTRL, 1);
}

u32 gic_read_line_count(gic_t *g)
{
    u32 type = io_read32_offset(g->dist, GIC_DIST_TYPE);
    return 32u * ((type & 0x1Fu) + 1u);
}

void gic_cpu_enable(gic_t *g, int enable)
{
    io_write32_offset(g->cpu, GIC_CPU_PRIMASK, 0xFFu);   /* allow all priorities */
    io_write32_offset(g->cpu, GIC_CPU_CTRL, enable ? 1u : 0u);
    cpu_barrier_dsb();
}

void gic_enable_irq(gic_t *g, u32 irq)
{
    io_write32_offset(g->dist, GIC_DIST_ISENABLER + ((irq / 32u) * 4u), 1u << (irq % 32u));
}

void gic_disable_irq(gic_t *g, u32 irq)
{
    io_write32_offset(g->dist, 0x180u + ((irq / 32u) * 4u), 1u << (irq % 32u));
}

void gic_set_priority(gic_t *g, u32 irq, u8 prio)
{
    uintptr_t r = g->dist + GIC_DIST_IPRIORITY + (irq & ~3u);
    u32 shift = (irq & 3u) * 8u;
    u32 v = io_read32(r);

    v &= ~(0xFFu << shift);
    v |= ((u32)prio) << shift;
    io_write32(r, v);
}

void gic_set_target_cpu0(gic_t *g, u32 irq)
{
    if (irq < 32u)
        return;
    io_write32_offset(g->dist, GIC_DIST_ITARGETS + ((irq / 4u) * 4u), 0x01000000u >> (((irq % 4u) * 8u)));
}

void gic_set_edge_triggered(gic_t *g, u32 irq, int edge)
{
    uintptr_t r = g->dist + GIC_DIST_ICFG + (irq / 16u) * 4u;
    u32 shift = (irq % 16u) * 2u;
    u32 v = io_read32(r);

    v &= ~(3u << shift);
    v |= (edge ? 2u : 0u) << shift;
    io_write32(r, v);
}

u32 gic_acknowledge(gic_t *g)
{
    return io_read32_offset(g->cpu, GIC_CPU_IACK);
}

void gic_end_of_interrupt(gic_t *g, u32 irq)
{
    io_write32_offset(g->cpu, GIC_CPU_EOI, irq);
}
