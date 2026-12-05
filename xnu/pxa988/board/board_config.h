/*
 * Marvell PXA988 / PXA986 -- the goyawifi board (Galaxy Tab 3 Lite 7.0, SM-T110).
 *
 * This is pexpert/pexpert/arm/board_config.h filled in for one board. Upstream it
 * is an empty file guarded by _PEXPERT_ARM_BOARD_CONFIG_H, and pe_identify_machine.c
 * includes it with
 *
 *     #if defined(__arm__)
 *     #include <pexpert/arm/board_config.h>
 *
 * so a board declares itself here and nowhere else. Two macros are read:
 *
 *   ARM_BOARD_CLASS_<name>  which timebase the board has. pe_identify_machine.c
 *                           switches on it, and without one the ARM branch of
 *                           pe_arm_init_timer() ends in 'return 0' -- interrupts
 *                           never start and the kernel dies before it can panic.
 *   BOARD_CONFIG_PXA988     the board's own name, for the rest of the tree.
 *
 * The PXA988 has no Apple AIC. Its interrupt controller is the Cortex-A9 GIC,
 * which is memory mapped like any other register block, so the timebase is the
 * generic 'fleh_fiq_generic' handler with a decrementer read straight from the
 * MPcore private timer. That is why the class here is GENERIC and not T8002.
 */

#ifndef _PEXPERT_ARM_BOARD_CONFIG_H
#define _PEXPERT_ARM_BOARD_CONFIG_H

#define BOARD_CONFIG_PXA988             1

/*
 * The board's timebase: a generic GIC + private timer, no AIC, no PMGR.
 *
 * pe_identify_machine.c is compiled with this header in scope, so this macro is
 * the whole hook. What it selects:
 *   - fleh_fiq_generic as the FIQ handler (osfmk/arm/locore.s)
 *   - pxa988_get_decrementer / pxa988_set_decrementer, declared here and
 *     defined in xnu/pxa988/board/pxa988_timebase.c
 */
#define ARM_BOARD_CLASS_PXA988          1

#include <pexpert/arm/pxa988_timebase.h>

#endif /* ! _PEXPERT_ARM_BOARD_CONFIG_H */
