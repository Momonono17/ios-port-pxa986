/* Marvell PXA98x interrupt controller (mrvl,mmp-intc) at 0xd4282000.
 *
 * Register layout taken from the Linux driver
 * drivers/irqchip/irq-mmp.c (mmp_intc / mmp2_intc) which the T110 kernel
 * uses for PXA986. Offsets are in 32-bit words from the base:
 *   +0x00  interrupt cause 0 (sources 0..31)   -- read/clear
 *   +0x04  mask 0          (1 = masked)
 *   +0x08  cause 1 (sources 32..63)
 *   +0x0C  mask 1
 *   +0x10  cause 2 (sources 64..95)            (mmp2 only)
 *   +0x14  mask 2
 *   +0x18  int_select (edge/level), mmp2 only
 * The controller output is cascaded into GIC SPI 1 on this SoC.
 *
 * TO BE VERIFIED ON THE TABLET: none of this has been checked against the
 * hardware yet. */
#ifndef PXA986_ICU_H
#define PXA986_ICU_H

#include "types.h"

#define PXA_ICU_CAUSE0   0x00u
#define PXA_ICU_MASK0    0x04u
#define PXA_ICU_CAUSE1   0x08u
#define PXA_ICU_MASK1    0x0Cu
#define PXA_ICU_CAUSE2   0x10u
#define PXA_ICU_MASK2    0x14u
#define PXA_ICU_SELECT   0x18u

#define PXA_ICU_NUM_IRQ  96u
#define PXA_GIC_ICU_CASCADE 33u   /* GIC SPI 1 */

void icu_init(uintptr_t icu_base);
void icu_mask(uintptr_t icu_base, u32 irq);
void icu_unmask(uintptr_t icu_base, u32 irq);
u32  icu_read_cause(uintptr_t icu_base, int bank);
/* Returns the first pending unmasked IRQ number, or -1. Clears it. */
int  icu_acknowledge(uintptr_t icu_base);

#endif
