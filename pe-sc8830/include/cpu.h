/* Cortex-A9 control primitives used by the platform expert. */
#ifndef PXA986_CPU_H
#define PXA986_CPU_H

#include "types.h"

static inline void cpu_barrier_dsb(void)
{
    __asm__ volatile("dsb" ::: "memory");
}

static inline void cpu_barrier_isb(void)
{
    __asm__ volatile("isb" ::: "memory");
}

static inline u32 cpu_read_id(void)
{
    u32 v;
    __asm__ volatile("mrc p15, 0, %0, c0, c0, 5" : "=r"(v));
    return v;                       /* [9:8] = core, [1:0] = cluster */
}

static inline u32 cpu_read_periphbase(void)
{
    u32 v;
    __asm__ volatile("mrc p15, 4, %0, c15, c0, 0" : "=r"(v));
    return v;
}

static inline u32 cpu_read_ctr(void)
{
    u32 v;
    __asm__ volatile("mrc p15, 0, %0, c0, c0, 1" : "=r"(v));
    return v;
}

static inline u64 cpu_read_cntfrq(void)
{
    u32 v;
    __asm__ volatile("mrc p15, 0, %0, c14, c0, 0" : "=r"(v));
    return v;
}

static inline void cpu_irq_enable(void)
{
    __asm__ volatile("cpsie if" ::: "memory");
}

static inline void cpu_irq_disable(void)
{
    __asm__ volatile("cpsid if" ::: "memory");
}

/* Enter WFI. Safe with IRQs masked: the timer interrupt is level based. */
static inline void cpu_wait_for_interrupt(void)
{
    __asm__ volatile("wfi" ::: "memory");
}

void cpu_halt(void) __attribute__((noreturn));

#endif
