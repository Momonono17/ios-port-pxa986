/*
 * The PXA988's timebase, as pe_identify_machine.c needs it.
 *
 * Kept in its own header so the two declarations a board must provide are in one
 * place a reader can find, and so board_config.h stays what it is upstream: a
 * short file that names the board.
 *
 * The decrementer is the Cortex-A9 private timer in the MPcore block at
 * 0xF8F00600. It counts DOWN from the load register, and the kernel wants a
 * counter that counts up and is not reset by anything it does not do itself, so
 * the pair below reads the down-counter and negates it: 0 - count, which is
 * monotonic until the 32-bit wrap. That wrap is the reason the value is 32 bits
 * and not 64 -- the interface is uint32_t.
 *
 * The addresses come from xnu/pxa988/pxa988.h, which cites its source (the T110
 * kernel tree, arch/arm/mach-mmp/pxa988.c). NOT YET CONFIRMED ON THE TABLET.
 */

#ifndef _PXA988_TIMEBASE_H_
#define _PXA988_TIMEBASE_H_

#include <stdint.h>

/* The Cortex-A9 private timer, in the MPcore peripheral block. */
#define PXA988_MPCORE_PERIPH_BASE       0xF8F00000u
#define PXA988_A9_TIMER_OFFSET          0x600u
#define PXA988_A9_TIMER_LOAD            (PXA988_MPCORE_PERIPH_BASE + 0x600u)
#define PXA988_A9_TIMER_COUNT           (PXA988_MPCORE_PERIPH_BASE + 0x604u)
#define PXA988_A9_TIMER_CTRL            (PXA988_MPCORE_PERIPH_BASE + 0x608u)
#define PXA988_A9_TIMER_ISR             (PXA988_MPCORE_PERIPH_BASE + 0x60Cu)

/* The GIC, also in the MPcore block. */
#define PXA988_GIC_DIST_BASE            0xF8F01000u
#define PXA988_GIC_CPU_BASE             0xF8F00100u

/* Timer control bits, ARM Cortex-A9 TRM 4.4. */
#define PXA988_A9_TIMER_CTRL_ENABLE     0x1u
#define PXA988_A9_TIMER_CTRL_AUTORELOAD 0x2u
#define PXA988_A9_TIMER_CTRL_IRQ_ENABLE 0x4u

/*
 * The two functions a board must give pe_identify_machine.c. They are named with
 * the board in them so a second board in the same tree cannot collide, and
 * board_config.h picks them up through the macros pe_identify_machine.c reads.
 */
uint32_t pxa988_get_decrementer(void);
void     pxa988_set_decrementer(uint32_t value);

#endif /* _PXA988_TIMEBASE_H_ */
