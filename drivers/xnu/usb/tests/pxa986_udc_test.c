/* Host self-test for the PXA986 UDC register layer (no hardware). */
#include <stdio.h>
#include <string.h>
#include "../pxa986_udc.h"

static uint32_t cap_regs[0x100 / 4];
static uint32_t phy_regs[0x100 / 4];
static int failures;

static void expect(int ok, const char *what)
{
    printf("  %-48s %s\n", what, ok ? "ok" : "FAIL");
    if (!ok) failures++;
}

/* Fake hardware: the PHY PLL locks, and a USB reset completes. */
static void fake_hw(pxa_udc_t *u)
{
    if (u->phy == phy_regs && phy_regs[PHY_PLL_REG1 / 4] & PHY_PU_PLL)
        phy_regs[PHY_PLL_REG1 / 4] |= PHY_PLL_READY;
    if (u->cap == cap_regs)
        cap_regs[UDC_USBCMD / 4] &= ~USBCMD_RST;
}

int main(void)
{
    pxa_udc_t u = { cap_regs, phy_regs, fake_hw };

    printf("PXA986 UDC host self-test\n");

    /* PHY: PLL is ready immediately in the fake, so init must succeed. */
    expect(udc_phy_init(&u, 10) == 0, "PHY PLL comes up");
    expect(phy_regs[PHY_PLL_REG1 / 4] & PHY_PU_PLL, "PHY PLL power bit set");
    expect(phy_regs[PHY_PLL_REG1 / 4] & PHY_CLK_BLK_EN, "PHY clock block enabled");

    phy_regs[PHY_PLL_REG1 / 4] = 0;
    u.poll_hook = NULL;                 /* PLL never locks: must time out */
    expect(udc_phy_init(&u, 10) == -1, "PHY timeout is reported");
    u.poll_hook = fake_hw;

    /* Controller: reset clears itself, then device mode sticks. */
    memset(cap_regs, 0, sizeof(cap_regs));
    cap_regs[UDC_USBMODE / 4] = 0;
    expect(udc_init_device(&u, 10) == 0, "device mode is selected");
    expect((cap_regs[UDC_USBMODE / 4] & USBMODE_CM_MASK) == USBMODE_CM_DEVICE, "USBMODE is device");
    expect(cap_regs[UDC_USBMODE / 4] & USBMODE_SLOM, "setup lockout off");

    /* Address: 7-bit value in bits 31:25, valid bit 24. */
    udc_set_address(&u, 0x2A);
    expect((cap_regs[UDC_DEVICEADDR / 4] >> 25) == 0x2A, "address 0x2A in bits 31:25");
    expect(cap_regs[UDC_DEVICEADDR / 4] & DEVICEADDR_USBADRA, "address marked valid");

    /* Run / stop. */
    udc_run(&u, 1);
    expect(cap_regs[UDC_USBCMD / 4] & USBCMD_RS, "run bit set");
    udc_run(&u, 0);
    expect(!(cap_regs[UDC_USBCMD / 4] & USBCMD_RS), "run bit cleared");

    /* Interrupt mask and status acknowledge (write 1 to clear). */
    udc_enable_irqs(&u, USBSTS_UI | USBSTS_PCI | USBSTS_URI);
    expect(cap_regs[UDC_USBINTR / 4] == (USBSTS_UI | USBSTS_PCI | USBSTS_URI), "interrupt mask written");

    cap_regs[UDC_USBSTS / 4] = USBSTS_PCI | USBSTS_URI;
    expect(udc_ack_status(&u) == (USBSTS_PCI | USBSTS_URI), "status read");
    expect(cap_regs[UDC_USBSTS / 4] == (USBSTS_PCI | USBSTS_URI), "status written back to clear");

    printf(failures ? "SELF-TEST FAILED (%d failures)\n" : "SELF-TEST OK (0 failures)\n", failures);
    return failures ? 1 : 0;
}
