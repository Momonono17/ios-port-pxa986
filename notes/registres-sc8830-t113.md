# Spreadtrum SC8830 / SC7730S (SM-T113, `goyavewifi`) Hardware Map

Hardware reference for porting the iOS 9 / XNU skeleton from the Samsung Galaxy Tab 3 Lite 7.0 **SM-T110** (`goyawifi`, Marvell PXA986) to the **SM-T113** (`goyavewifi`, Samsung Galaxy Tab 3 Lite 7.0 Value Edition, Spreadtrum SC8830 / SC7730S).

Sources:
- `Thunderoar/latest_goyave_kernel`: `arch/arm/boot/dts/sprd-scx35_goyavewifi_rev04.dts`, `sprd-scx35.dtsi`, `sprd-scx35_sc7730.dtsi`, `arch/arm/mach-sc/include/mach/__hardware-sc8830.h`
- `vizPilot/edk2-goyavewifi`: `SC8830Pkg/Devices/goyavewifi.dsc`, `SC8830Pkg/SC8830Pkg.dsc`, `SC8830Pkg/AcpiTables/Common/APIC.dsl`
- `NhlalukoG/android_device_samsung_goyave3g`: `BoardConfig.mk`

## T110 (`goyawifi`) vs T113 (`goyavewifi`)

| Subsystem | T110 (`goyawifi`, PXA986) | T113 (`goyavewifi`, SC8830) |
|---|---|---|
| CPU | Dual-core ARM Cortex-A9 @ 1.2 GHz | Quad-core ARM Cortex-A7 @ 1.3 GHz |
| DRAM | `0x00000000` (1 GiB) | `0x80000000`..`0xBFFFFFFF` (1 GiB) |
| `boot.img` kernel load | `0x10008000` (S-Boot) / `0x30000800` (U-Boot) | `0x80008000` (`BOARD_KERNEL_BASE 0x00000000` + `0x8000`) |
| `boot.img` ramdisk / tags | `0x11000000` / `0x10000100` | `0x81000000` (or `0x85500000`) / `0x80000100` |
| GIC Distributor | `0xD1DFF000` (PL390) | `0x12001000` (GIC-400 v2) |
| GIC CPU Interface | `0xD1DFE100` | `0x12002000` |
| System Timer | A9 Private Timer (`PERIPHBASE+0x600`) + MMP Timer0 (`0xD4014000`) | ARM Generic Timer (CNTPCT/CNTP_TVAL @ 26 MHz, PPI 30/29) + SPRD SYSCNT (`0x40230000`) / APTIMER0 (`0x40220000`) |
| Console UART | UART1 `0xD4017000` (16550) | UART1 `0x70100000` (`ttyS1,115200n8`, Spreadtrum UART, SPI 3 / GIC 35) |
| Framebuffer | `0x17000000` (1024x600, 32 bpp) | `0x9EEF4000` (1024x600, 16/32 bpp, reserved `0x708000`) |
| Display Controller | Marvell LCD (`0xD420B000`) + DSI1 (`0xD420B800`) | SPRD DISPC/LCDC (`0x20800000`) + DSI (`0x21800000`) |
| eMMC / SDHCI | `0xD4281000` (eMMC) / `0xD4280000` (SD) | `0x20600000` (eMMC, SPI 60) / `0x20300000` (SD0, SPI 57) / `0x20400000` (SD1) |
| I2C / Touchscreen | TWSI1 `0xD4010800`, Zinitix BT532 @ `0x20` | I2C1 `0x70600000` (SPI 12), Melfas MMS (`mms_ts`) @ `0x48` (IRQ GPIO 82) |
| GPIO / Pinmux | `0xD4019000` / `0xD401E000` | `0x40280000` (SPI 35) / `0x402A0000` |
| Watchdog | `0xD4080000` | `0x40290000` (ADI WDT) / `0x40320000` (CA7 WDT) |
| USB OTG | `0xD4208000` (PXA UDC) | `0x20200000` (DWC2 / MUSB OTG, SPI 55) |
| Reserved RAM | Modem `0x06000000..0x080FFFFF` | SMEM `0x87800000..0x87A3FFFF`, CPW `0x88000000..0x89BFFFFF`, FB `0x9EEF4000..0x9F5FBFFF`, ION `0x9F5FC000..0x9FAFFFFF` |

## Physical Register Map (SC8830)

### Core & Interrupts
- `0x12001000` (4 KiB): GIC-400 Distributor
- `0x12002000` (4 KiB): GIC-400 CPU Interface
- `CP15 CNTFREQ` / Arch Timer: `26000000` Hz (26 MHz); PPIs: Secure Phys `29`, Non-Secure Phys `30`, Virt `27`, Hyp `26`

### AHB Peripherals (`0x20000000`)
- `0x20200000` (4 KiB): USB OTG (SPI 55, GIC 87)
- `0x20300000` (4 KiB): SDIO0 / microSD (SPI 57, GIC 89)
- `0x20400000` (4 KiB): SDIO1 / Wi-Fi SDIO
- `0x20600000` (4 KiB): eMMC / SDIO3 (SPI 60, GIC 92)
- `0x20800000` (4 KiB): LCDC / DISPC0 (SPI 46/48/49)
- `0x21800000` (4 KiB): MIPI DSI host

### AON / Always-On Peripherals (`0x40000000`)
- `0x40200000` (4 KiB): SPRD INTC (legacy interrupt controller)
- `0x40220000` (4 KiB): AP Timer 0
- `0x40230000` (4 KiB): System Counter (SYSCNT)
- `0x40280000` (4 KiB): Digital GPIO (`d_gpio_gpio`, SPI 35, GIC 67; Home key = GPIO 113, Touch IRQ = GPIO 82)
- `0x40290000` (4 KiB): Watchdog
- `0x402A0000` (4 KiB): Pinmux (`sprd,pinctrl`)
- `0x40320000` (4 KiB): Cortex-A7 Watchdog

### APB Peripherals (`0x70000000`)
- `0x70000000` (4 KiB): UART0 (SPI 2, GIC 34)
- `0x70100000` (4 KiB): UART1 (console `ttyS1`, SPI 3, GIC 35)
- `0x70200000` (4 KiB): UART2 (SPI 4, GIC 36)
- `0x70300000` (4 KiB): UART3 (SPI 5, GIC 37)
- `0x70500000` (4 KiB): I2C0 (SPI 11, GIC 43)
- `0x70600000` (4 KiB): I2C1 (SPI 12, GIC 44; Melfas MMS touchscreen at `0x48`)
- `0x70700000` (4 KiB): I2C2 (SPI 13, GIC 45)
