# SM-T113 (`goyavewifi`, Spreadtrum SC8830) XNU Drivers

Ported from `drivers/xnu/` (SM-T110 / PXA986) to the Samsung Galaxy Tab 3 Lite 7.0 VE (SM-T113, Spreadtrum SC8830 / SC7730S):

- `uart/sc8830_serial.c`: Spreadtrum UART (`0x70100000` UART1 console)
- `timer/sc8830_timer.c`, `sc8830_timer.h`: ARM Arch Timer (26 MHz) + SPRD SYSCNT (`0x40230000`) / APTIMER0 (`0x40220000`)
- `mmc/sc8830_sdhci.c`: Spreadtrum SDHCI (`0x20300000` microSD, `0x20600000` eMMC, `0x20400000` SDIO)
- `lcd/sc8830_lcd.c`: Spreadtrum DISPC (`0x20800000`) + MIPI DSI (`0x21800000`), FB `0x9EEF4000` (1024x600)
- `i2c/sc8830_i2c.c`: Spreadtrum I2C (`0x70500000`..`0x70700000`)
- `touch/mms_ts.c`: Melfas MMS capacitive touchscreen (I2C1 @ `0x48`, GPIO 82 IRQ, 1024x600)
- `gpio/sc8830_gpio.c`: Spreadtrum Digital GPIO (`0x40280000`) & Pinmux (`0x402A0000`)
- `usb/sc8830_udc.c`, `sc8830_udc.h`: Spreadtrum DWC2 USB OTG (`0x20200000`)
