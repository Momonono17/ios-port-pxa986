# USB device controller (PXA986 UDC)

Register layer for the PXA988/PXA986 USB device controller (ChipIdea style) and its UTMI PHY.

| File | Role |
|------|------|
| `pxa986_udc.h` | addresses, register offsets, bit names |
| `pxa986_udc.c` | PHY bring-up, controller reset, device mode, address, run/stop, interrupts |
| `tests/pxa986_udc_test.c` | host self-test with a fake register block |

Addresses (T110 kernel, `regs-usb.h`): controller `0xD4208000` (cap range 0x100), PHY `0xD4207000`.

Host test:

    cd drivers/xnu/usb
    cc -Wall -Wextra -I. pxa986_udc.c tests/pxa986_udc_test.c -o t && ./t

Status: host-tested only. Not built against XNU and not run on the tablet.

To verify on the tablet:
- The operational register offsets (USBCMD +0x00, USBSTS +0x04, USBINTR +0x08, DEVICEADDR +0x14, PORTSC +0x44, USBMODE +0x68) follow the standard ChipIdea layout. Confirm them against the CAPLENGTH value in the capability registers.
- The PHY PLL bits (PU_PLL, CLK_BLK_EN, PLL_READY) must match what the bootloader already set up.
- The USB pins and the VBUS detect GPIO are not covered here.
