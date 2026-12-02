/* PXA986 UDC register layer. See pxa986_udc.h. Host-tested only. */
#include "pxa986_udc.h"

#define REG(base, off) ((base)[(off) / 4u])

static int wait_clear(pxa_udc_t *u, volatile uint32_t *base, uint32_t off, uint32_t bit, uint32_t limit)
{
    while (limit--) {
        if (u->poll_hook)
            u->poll_hook(u);
        if (!(REG(base, off) & bit))
            return 0;
    }
    return -1;
}

static int wait_set(pxa_udc_t *u, volatile uint32_t *base, uint32_t off, uint32_t bit, uint32_t limit)
{
    while (limit--) {
        if (u->poll_hook)
            u->poll_hook(u);
        if (REG(base, off) & bit)
            return 0;
    }
    return -1;
}

int udc_phy_init(pxa_udc_t *u, uint32_t poll_limit)
{
    /* Power the PLL, enable the clock block, then wait for PLL_READY. */
    REG(u->phy, PHY_PLL_REG1) |= PHY_PU_PLL | PHY_CLK_BLK_EN;
    return wait_set(u, u->phy, PHY_PLL_REG1, PHY_PLL_READY, poll_limit);
}

int udc_init_device(pxa_udc_t *u, uint32_t poll_limit)
{
    volatile uint32_t *op = u->cap;   /* operational base is cap + CAPLENGTH */

    REG(op, UDC_USBCMD) |= USBCMD_RST;
    if (wait_clear(u, op, UDC_USBCMD, USBCMD_RST, poll_limit) < 0)
        return -1;

    REG(op, UDC_USBMODE) = USBMODE_CM_DEVICE | USBMODE_SLOM;
    if ((REG(op, UDC_USBMODE) & USBMODE_CM_MASK) != USBMODE_CM_DEVICE)
        return -1;
    return 0;
}

void udc_set_address(pxa_udc_t *u, uint8_t addr)
{
    REG(u->cap, UDC_DEVICEADDR) = DEVICEADDR_USBADR(addr) | DEVICEADDR_USBADRA;
}

void udc_run(pxa_udc_t *u, int run)
{
    if (run)
        REG(u->cap, UDC_USBCMD) |= USBCMD_RS;
    else
        REG(u->cap, UDC_USBCMD) &= ~USBCMD_RS;
}

uint32_t udc_ack_status(pxa_udc_t *u)
{
    uint32_t sts = REG(u->cap, UDC_USBSTS);
    REG(u->cap, UDC_USBSTS) = sts;     /* write 1 to clear */
    return sts;
}

void udc_enable_irqs(pxa_udc_t *u, uint32_t mask)
{
    REG(u->cap, UDC_USBINTR) = mask;
}
