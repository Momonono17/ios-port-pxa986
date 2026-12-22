/* Spreadtrum SC8830 DWC2 USB OTG controller stub for XNU (SM-T113). */
#include "sc8830_udc.h"

int sc8830_udc_probe(uintptr_t base)
{
    uint32_t snpsid = *(volatile uint32_t *)(base + DWC2_GSNPSID);
    /* Synopsys DWC2 core IDs start with 0x4F54xxxx ("OT"). */
    return ((snpsid & 0xFFFF0000u) == 0x4F540000u) ? 0 : -1;
}
