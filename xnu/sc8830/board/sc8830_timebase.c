/*
 * Spreadtrum SC8830 timebase using the Cortex-A7 ARM Generic Timer (CNTP_TVAL).
 */

#include <mach/mach_types.h>
#include <pexpert/pexpert.h>
#include <pexpert/arm/sc8830_timebase.h>

uint32_t
sc8830_get_decrementer(void)
{
    uint32_t tval;
    __asm__ volatile("mrc p15, 0, %0, c14, c2, 0" : "=r"(tval));
    return (uint32_t)(0u - tval);
}

void
sc8830_set_decrementer(uint32_t value)
{
    uint32_t tval = (uint32_t)(0u - value);
    __asm__ volatile("mcr p15, 0, %0, c14, c2, 0" :: "r"(tval));
    __asm__ volatile("mcr p15, 0, %0, c14, c2, 1" :: "r"(1u));
}
