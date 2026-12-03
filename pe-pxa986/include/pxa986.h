/* PXA986 address map used by the platform expert.
 *
 * Every address below comes from the T110 kernel sources
 * (arch/arm/mach-mmp/pxa988.c, irq.c, regs-timers.h, the DTS files) and is
 * recorded in notes/registres-pxa986.md. NONE of it is verified on hardware
 * yet: anything the PE depends on at boot is checked at runtime and reported
 * on the console instead of being trusted blindly. */
#ifndef PXA986_PXA986_H
#define PXA986_PXA986_H

#include "types.h"

/* --- CPU: Cortex-A9 MPCore (public ARM DDI 0407) ------------------------- */
#define CORTEX_A9_SCU_BASE        0xD1DFE000u  /* PXA988 family, T110 kernel addr-map.h (PERI_PHYS_BASE) */

#define CPU_PERIPHBASE_REG        0x00000004u  /* PERIPHBASE, CP15 c15 */
#define CPU_CTR_REG               0x00000000u  /* CTR, CP15 c0 */

/* GIC (PL390) */
#define GIC_DIST_BASE             0xD1DFF000u
#define GIC_CPU_BASE              0xD1DFE100u
#define GIC_DIST_CTRL             0x000u
#define GIC_DIST_TYPE             0x004u
#define GIC_DIST_ISENABLER        0x100u
#define GIC_DIST_IPRIORITY        0x400u
#define GIC_DIST_ITARGETS         0x800u
#define GIC_DIST_ICFG             0xC00u
#define GIC_CPU_CTRL              0x000u
#define GIC_CPU_PRIMASK           0x004u
#define GIC_CPU_IACK              0x00Cu
#define GIC_CPU_EOI               0x010u

/* Cortex-A9 private timer (per core) */
#define A9_TIMER_BASE             0xD1DFE600u
#define A9_TIMER_LOAD             0x00u
#define A9_TIMER_VALUE            0x04u
#define A9_TIMER_CTRL             0x08u
#define A9_TIMER_ISR              0x0Cu
#define A9_TIMER_CTRL_ENABLE      (1u << 0)
#define A9_TIMER_CTRL_AUTORELOAD  (1u << 1)
#define A9_TIMER_CTRL_IRQ         (1u << 2)
#define A9_TIMER_ISR_EVENT        (1u << 0)

#define A9_GTIMER_BASE            0xD1DFE200u  /* global timer (64-bit) */

/* --- Marvell APB peripherals -------------------------------------------- */
#define PXA_APB_BASE              0xD4000000u
#define PXA_APB_SIZE              0x00200000u

#define PXA_UART0_BASE            0xD4036000u
#define PXA_UART1_BASE            0xD4017000u
#define PXA_UART2_BASE            0xD4018000u

#define PXA_ICU_BASE              0xD4282000u  /* mrvl,mmp-intc */
#define PXA_ICU_SIZE              0x00001000u
#define PXA_APMU_BASE             0xD4282800u

#define PXA_TIMER0_BASE           0xD4014000u  /* timer0 (6 channels) */
#define PXA_TIMER1_BASE           0xD4016000u  /* timer1 */

#define PXA_LCD_BASE              0xD420B000u
#define PXA_DSI1_BASE             0xD420B800u
#define PXA_DSI2_BASE             0xD420BA00u

#define PXA_SDH0_BASE             0xD4280000u
#define PXA_SDH1_BASE             0xD4280800u
#define PXA_SDH2_BASE             0xD4281000u

/* --- DRAM: to be confirmed on the tablet -------------------------------- */
#define PXA_DRAM_BASE             0x00000000u
#define PXA_DRAM_PE_LOAD          0x10008000u  /* matches the U-Boot image address */

#endif
