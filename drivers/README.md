# Drivers: what has to be written, and in what order

The port needs its own drivers: the PXA986 has no Apple peripherals, so
nothing from an existing Apple platform can be reused. Each driver below is
written from the SoC side and attaches through XNU's driver registry once the
platform expert is up.

Written so far, in `xnu/` (each with a host self-test and a README):

| Driver | Status |
|--------|--------|
| `xnu/uart` | register layer + XNU hooks, host self-test |
| `xnu/mmc` (SDHCI/eMMC) | register layer + XNU hooks, host self-test |
| `xnu/lcd` (+ DSI) | register layer + XNU hooks, host self-test; panel timing still a placeholder |
| `xnu/gpio` | register layer, host self-test |
| `xnu/i2c` | register layer, host self-test |
| `xnu/touch` (BT532) | protocol layer, host self-test |

The GPU (galcore/Vivante) is not written: it is the largest piece and the
least useful before a working 2D framebuffer.

## Order, and why that order

| # | Driver | Why it comes here | Source of truth for the registers |
|---|--------|-------------------|-----------------------------------|
| 1 | `xnu/uart` | The kernel needs its own console before anything else can be debugged. | PXA 16550 layout (already used by the PE) + `pxa988.c` for base/IRQ |
| 2 | `xnu/mmc` (SDHCI) | Root device: without storage there is no userland and no XNU image to boot from. | Standard SDHCI spec + the controller bases in the notes |
| 3 | `xnu/display` (LCD + DSI) | Framebuffer for the boot log and for XNU's early console. | T110 `pxa168fb` driver, `Lcd_mipi2lvds_vx5b3d.c` |
| 4 | `xnu/i2c` + `xnu/kexts/BT532` | Touch. Needs I2C first. | T110 `bt532_ts.c`, `board-goya-input.c` |
| 5 | `xnu/gpio` | Shared by touch IRQ, backlight and the MMC card detect. | T110 `gpio-pxa.c` |
| 6 | `xnu/wifi` | SD8777 over SDIO. Last, because it needs both SDHCI and the SDIO stack. | T110 wireless driver |
| 7 | power / audio | Needed for a usable device, not for a first boot. | T110 PMU and ASoC code |

## What every driver here must do

1. **Probe by reading, not by assuming.** Read an ID or a status register and
   refuse to attach if it does not answer. The PE already prints these probes,
   so a driver can reuse the same test.
2. **Take its addresses from `../pe-pxa986/include/pxa986.h`.** No magic
   numbers inside a driver; if an address turns out to be wrong on the tablet,
   there is exactly one place to fix it.
3. **Use `io_read32_offset`/`io_write32_offset`.** They are the only MMIO path,
   so changing the device mapping later does not touch any driver.
4. **State its verification status** at the top of the file: which parts come
   from the T110 kernel, which from a public spec, and what has actually been
   seen on hardware.

## Known unknowns, per driver

- **UART**: which port is on the debug pads, the UART clock, and whether the
  bootloader leaves the pin mux configured.
- **SDHCI**: which controller is eMMC (the T110 sources disagree on the
  numbering, see the notes), bus width, and the card detect GPIO.
- **Display**: panel timing and the VX5B3D bridge's I2C/SPI programming
  sequence. Without the panel datasheet this has to be captured from the
  running Android.
- **Touch**: BT532 firmware loading and the exact interrupt polarity.
- **WiFi**: SD8777 SDIO function layout and firmware blobs.
