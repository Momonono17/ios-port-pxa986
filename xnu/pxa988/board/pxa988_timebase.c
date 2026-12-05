/*
 * The PXA988's timebase, for the ARM branch of pe_identify_machine.c.
 *
 * pe_identify_machine.c builds a struct tbd_ops for the board and hands it to
 * ml_init_timebase(); osfmk/arm/machine_routines.c keeps it in
 * rtclock_timebase_func. The FIQ handler is fleh_fiq_generic (osfmk/arm/locore.s),
 * and the two functions below are the read and the write of the decrementer.
 *
 * The counter the kernel wants counts UP and is not disturbed by anything except
 * itself. The Cortex-A9 private timer counts DOWN from PXA988_A9_TIMER_LOAD, so
 * reading it means negating it. A wrap is possible, and the interface is 32 bits,
 * so the kernel's own arithmetic handles it the way it handles every other board.
 *
 * Register access goes through the volatile pointer rather than through ml_io_map:
 * this runs before the VM has anything to map with, and the MPcore block is a
 * fixed physical address that needs no translation at the address space the
 * kernel runs in when this is called. If the MMU is later configured to unmap it,
 * this is the file that must be revisited -- and the reason is written here
 * instead of being discovered from a hang.
 *
 * NOT YET RUN ON THE TABLET.
 */

#include <mach/mach_types.h>
#include <pexpert/pexpert.h>
#include <pexpert/arm/pxa988_timebase.h>

#define PXA988_REG32(addr)  (*(volatile uint32_t *)(uintptr_t)(addr))

uint32_t
pxa988_get_decrementer(void)
{
	return (uint32_t)(0u - PXA988_REG32(PXA988_A9_TIMER_COUNT));
}

void
pxa988_set_decrementer(uint32_t value)
{
	/* Negate back: the timer loads a down-counting value. */
	PXA988_REG32(PXA988_A9_TIMER_LOAD) = (uint32_t)(0u - value);
	PXA988_REG32(PXA988_A9_TIMER_CTRL) =
	    PXA988_A9_TIMER_CTRL_ENABLE | PXA988_A9_TIMER_CTRL_AUTORELOAD;
}
