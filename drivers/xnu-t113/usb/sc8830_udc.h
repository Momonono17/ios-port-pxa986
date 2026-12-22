#ifndef SC8830_UDC_H
#define SC8830_UDC_H

#include <stdint.h>

#define SC8830_USB_BASE     0x20200000u
#define SC8830_USB_IRQ      87u /* SPI 55 + 32 */

/* DWC2 OTG core registers */
#define DWC2_GOTGCTL        0x000u
#define DWC2_GAHBCFG        0x008u
#define DWC2_GUSBCFG        0x00Cu
#define DWC2_GRSTCTL        0x010u
#define DWC2_GINTSTS        0x014u
#define DWC2_GINTMSK        0x018u
#define DWC2_GSNPSID        0x040u
#define DWC2_DCFG           0x800u
#define DWC2_DCTL           0x804u

int sc8830_udc_probe(uintptr_t base);

#endif
