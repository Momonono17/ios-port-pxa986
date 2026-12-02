# PXA986 registers (work in progress)

Sources to use: public SoC documentation and the T110 kernel sources, without depending on Apple drivers.

- [ ] Interrupt controller: address, format
- [ ] Timers: address, frequency
- [ ] UART (debug): address, baud rate
- [ ] Display: controller, framebuffer
- [ ] Storage: eMMC/SD
- [ ] WiFi: SD8777 over SDIO

## Documentation status (research of 2 December 2026)

- No public PXA986 datasheet was found. A general specifications page (devicebeast) confirms the SoC and the T110/T111 tablets, without register details.
- The CPU is a Cortex-A9: the interrupt controller and private timers follow the public ARM documentation (GIC / Cortex-A9 MPCore, ARM DDI 0407). This is a solid base for the CPU side.
- Marvell-specific blocks (UART, SoC timers, display, MMC) are not publicly documented for the PXA986. The PXA3xx docs (Toradex) and the PXA168/MMP2 Linux sources are for other chips and should not be used as direct references.
- The most useful source is the T110 kernel (T110-android organisation), which contains the real addresses used by the SoC.

## Addresses extracted from the T110 kernel

Source: `arch/arm/mach-mmp/pxa988.c` and `include/` in `T110-android/android_kernel_samsung_goya`, commit `3c50b45`. The kernel explicitly supports PXA986 alongside PXA988 (`cpu_is_pxa986()` in `acpuclock-pxa988.c`), so these addresses are probably shared. TO BE VERIFIED ON THE TABLET before any use.

- APB base: 0xd4000000 (size 0x200000)
- UART0: 0xd4036000 (IRQ 4/5), UART1: 0xd4017000 (IRQ 21/22), UART2: 0xd4018000 (IRQ 23/24)
- I2C0: 0xd4011000, I2C1: 0xd4010800, I2C2: 0xd4037000
- Keypad: 0xd4012000
- APMU (power management): 0xd4282800
- USB device (UDC): 0xd4208000 (registers), 0xd4207000 (PHY)

Interrupt controller and timers (from `arch/arm/mach-mmp/irq.c`, `regs-timers.h`, and the DTS files):
- Interrupt controller (ICU): 0xd4282000, size 0x1000 (`mrvl,mmp-intc` / `mrvl,mmp2-intc`)
- Timers 1: APB base + 0x14000 = 0xd4014000 (`timer0` in pxa910.dtsi)
- Timers 2: APB base + 0x16000 = 0xd4016000 (`timer1` in pxa910.dtsi)
- Timers 3 (PXA1088 only): APB base + 0x1F000, not for this SoC

Display and storage (from `arch/arm/mach-mmp/pxa988.c`, `eden.c`, and the PMU register map):
- LCD controller: 0xd420b000 (registers up to 0xd420b1fc)
- DSI (display serial interface) 1: 0xd420b800; DSI 2: 0xd420ba00
- SDHCI / MMC controller 0 (eMMC or SD): 0xd4280000 (size 0x120)
- SDHCI / MMC controller 1: 0xd4280800 (size 0x120)
- SDHCI / MMC controller 2: 0xd4281000 (size 0x120)

Note: the MMC mapping differs between the PXA988 file (sdh1 at 0xd4280000) and the Eden file (sdh0 at 0xd4280000). Both start at 0xd4280000, so the base is the same, but the controller numbering is not. Confirm on the tablette which controller is the eMMC and which is the SD slot.

## UART (debug serial)

Candidates from the T110 kernel sources (`arch/arm/mach-mmp/pxa988.c` is the closest SoC match):
- UART1: base 0xd4017000, size 0x30, IRQ 21 (pxa988.c line 1226)
- UART2: base 0xd4018000, size 0x30, IRQ 23 (pxa988.c line 1227)
- Other files list 0xd4026000 (UART3, pxa168.c) and 0xd4016000 (UART4, mmp2.c).

Status: to verify on device. Confirm which UART is wired to the debug pads on the Tab 3 Lite before writing any code. Confirm IRQ numbers against the interrupt controller at 0xd4282000.

## Touch screen, display, GPU (from the T110 kernel, to verify on device)

Touch:
- Controller: BT532 (driver `drivers/input/touchscreen/bt532_ts.c`), declared in `arch/arm/mach-mmp/board-goya-input.c`
- I2C address: 0x20, on I2C bus 1 (CI2C2) with SCL on GPIO87 and SDA on GPIO88
- Interrupt: GPIO94 (TOUCH_IRQ, input, active per the driver)
- Note: an Atmel maXTouch driver (`atmel_mxt_ts.c`, `board_input_mxt.c`) exists in the tree, but it is used by other board variants, not the T110 path.

Display:
- Panel path: PXA986 MIPI DSI output, then a Quicklogic VX5B3D MIPI-to-LVDS bridge (`arch/arm/mach-mmp/onboard/Lcd_mipi2lvds_vx5b3d.c`, `board-goya-display.c`), with a pxa168fb framebuffer driver. The bridge also drives the backlight.
- Registers: LCD 0xD420B000, DSI1 0xD420B800, DSI2 0xD420BA00 (see above).

GPU:
- Driver: galcore (Vivante-style 3D core), source in `drivers/marvell/graphics/galcore_src/`. The Linux glue in `hal/os/linux/kernel/gc_hal_kernel_device.c` names the core `gc500`. Confirm the exact GPU model from the chip ID register on device before relying on it.
- Interrupt is wired through a GPIO handler in that file, not a standard IRQ line.

Status: all of the above comes from source reading. Nothing is verified on hardware.

## LCD registers, verified in the T110 kernel source (drivers/video/pxa168fb.h)

These are the real offsets from the LCD base 0xD420B000. Earlier stubs in this
repo used other values (0x20, 0x24, 0x2C, ...): those were wrong.

| Offset | Name | Notes |
|--------|------|-------|
| 0x00C0 | LCD_SPU_DMA_START_ADDR_Y0 | video layer framebuffer |
| 0x00E0 | LCD_SPU_DMA_PITCH_YC | video layer pitch |
| 0x00EC | LCD_SPU_DMA_HPXL_VLN | [15:0] pixels per line, [31:16] lines |
| 0x00F4 | LCD_CFG_GRA_START_ADDR0 | graphics layer framebuffer |
| 0x00F8 | LCD_CFG_GRA_START_ADDR1 | second buffer |
| 0x00FC | LCD_CFG_GRA_PITCH | bytes per line |
| 0x0104 | LCD_SPU_GRA_HPXL_VLN | [15:0] pixels per line, [31:16] lines |
| 0x0190 | LCD_SPU_DMA_CTRL0 | bit 8 graphics enable, bit 0 video enable, bits 19:16 graphics format |

Panel: 1024x600 (FURUIER HSD070PFW3, per lcd_tc35876x_boeot_wsvga_mipi.c).

U-Boot on the tablet reserves 0x258000 bytes at 0x17000000 in its device tree
(shown at boot: "reserving fdt memory region failed (addr=17000000
size=258000)"). 1024 * 600 * 4 = 0x258000, so this is very likely the screen
buffer. Not yet confirmed on hardware: `pe-pxa986/fb-test` is the test.
