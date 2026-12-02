/* PXA986 USB device controller (UDC), ChipIdea-style, plus its UTMI PHY.
 *
 * Register layer only, no XNU dependency. Addresses come from the T110 kernel
 * (arch/arm/mach-mmp/include/mach/regs-usb.h, PXA988_UDC_*). The operational
 * register offsets are the standard ChipIdea layout used by
 * drivers/usb/gadget/ci13xxx_udc.h (bit names copied from there).
 *
 * Verification status: host-tested only. Not run on the tablet.
 */
#ifndef PXA986_UDC_H
#define PXA986_UDC_H

#include <stdint.h>

#define PXA986_UDC_CAP_BASE   0xD4208000u   /* capability + operational regs */
#define PXA986_UDC_PHY_BASE   0xD4207000u   /* UTMI PHY */

/* Operational registers, relative to the operational base (cap + CAPLENGTH). */
#define UDC_USBCMD        0x00u
#define UDC_USBSTS        0x04u
#define UDC_USBINTR       0x08u
#define UDC_DEVICEADDR    0x14u
#define UDC_PORTSC        0x44u
#define UDC_USBMODE       0x68u

/* USBCMD */
#define USBCMD_RS         (1u << 0)
#define USBCMD_RST        (1u << 1)
/* USBSTS / USBINTR */
#define USBSTS_UI         (1u << 0)   /* transfer complete */
#define USBSTS_UEI        (1u << 1)   /* transfer error */
#define USBSTS_PCI        (1u << 2)   /* port change: connect/disconnect */
#define USBSTS_URI        (1u << 6)   /* USB reset */
#define USBSTS_SLI        (1u << 8)   /* suspend */
/* DEVICEADDR */
#define DEVICEADDR_USBADRA (1u << 24)
#define DEVICEADDR_USBADR(a) (((uint32_t)(a) & 0x7Fu) << 25)
/* USBMODE */
#define USBMODE_CM_MASK   (3u << 0)
#define USBMODE_CM_DEVICE (2u << 0)
#define USBMODE_SLOM      (1u << 3)   /* setup lockout off */

/* UTMI PHY registers (offsets inside the PHY block). */
#define PHY_UTMI_ID       0x00u
#define PHY_PLL_REG0      0x04u
#define PHY_PLL_REG1      0x08u
#define PHY_PLL_READY     (1u << 15)
#define PHY_PU_PLL        (1u << 13)
#define PHY_CLK_BLK_EN    (1u << 3)

typedef struct pxa_udc pxa_udc_t;
struct pxa_udc {
    volatile uint32_t *cap;     /* PXA986_UDC_CAP_BASE, mapped */
    volatile uint32_t *phy;     /* PXA986_UDC_PHY_BASE, mapped */
    /* Called on every poll iteration. Null on the device; the host test uses
     * it to let the fake hardware finish a reset. */
    void (*poll_hook)(pxa_udc_t *u);
};

/* Bring the PHY up and wait for its PLL. Returns 0, or -1 on timeout. */
int udc_phy_init(pxa_udc_t *u, uint32_t poll_limit);

/* Reset the controller and select device mode. Returns 0, or -1 on timeout. */
int udc_init_device(pxa_udc_t *u, uint32_t poll_limit);

void udc_set_address(pxa_udc_t *u, uint8_t addr);   /* sets the address, active */
void udc_run(pxa_udc_t *u, int run);                /* RS bit */
uint32_t udc_ack_status(pxa_udc_t *u);              /* read USBSTS, write back to clear */
void udc_enable_irqs(pxa_udc_t *u, uint32_t mask);

#endif
