/* Cortex-A9 MPCore helpers: SCU, private timer, global timer. */
#ifndef PXA986_A9MPCORE_H
#define PXA986_A9MPCORE_H

#include "types.h"
#include "pxa986.h"

#define A9_SCU_CTRL       0x00u
#define A9_SCU_CONFIG     0x04u
#define A9_SCU_CPU_STATUS 0x08u
#define A9_SCU_INV_ALL    0x0Cu

#define SCU_CTRL_ENABLE   (1u << 0)

void a9_scu_init(uintptr_t periphbase);
u32  a9_scu_cpu_count(uintptr_t periphbase);

/* Private timer: one-shot or auto-reload, in timer clocks. */
void a9_ptimer_init(uintptr_t periphbase, u32 load, int autoreload, int irq);
void a9_ptimer_stop(uintptr_t periphbase);
int  a9_ptimer_expired(uintptr_t periphbase);
void a9_ptimer_clear(uintptr_t periphbase);

/* Global timer: free-running 64-bit counter shared by both cores. */
void a9_gtimer_init(uintptr_t periphbase);
u64  a9_gtimer_read(uintptr_t periphbase);

#endif
