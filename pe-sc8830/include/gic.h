/* ARM PL390 GIC (Cortex-A9): distributor + CPU interface.
 * SPIs 32.. are wired to the Marvell ICU on the PXA986, so the GIC is only
 * enabled here to route the A9 private timer and the ICU cascade line. */
#ifndef PXA986_GIC_H
#define PXA986_GIC_H

#include "types.h"

#define GIC_SPI_COUNT_MAX 160

typedef struct {
    uintptr_t dist;
    uintptr_t cpu;
    u32 lines;
} gic_t;

void gic_init(gic_t *g, uintptr_t dist_base, uintptr_t cpu_base);
void gic_cpu_enable(gic_t *g, int enable);
void gic_enable_irq(gic_t *g, u32 irq);
void gic_disable_irq(gic_t *g, u32 irq);
void gic_set_priority(gic_t *g, u32 irq, u8 prio);
void gic_set_target_cpu0(gic_t *g, u32 irq);
void gic_set_edge_triggered(gic_t *g, u32 irq, int edge);
u32  gic_acknowledge(gic_t *g);
void gic_end_of_interrupt(gic_t *g, u32 irq);
u32  gic_read_line_count(gic_t *g);

#endif
