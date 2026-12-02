# PXA986 LCD + MIPI DSI driver for XNU

Status: **written, self-tested on the host, never built against XNU, never run
on the tablet.**

## What it is

`pxa986_lcd.c` programs the PXA986 LCD controller and the MIPI DSI host: the
framebuffer address and geometry, the DPI timing, the DSI video mode on 2
lanes, and enable/disable. The panel path is PXA986 DSI → Quicklogic VX5B3D
MIPI-to-LVDS bridge, as the T110 kernel does it.

Two layers, like the other drivers:

1. **Register layer** (`lcd_*`, `dsi_*`): plain C, host testable. Every field
   is written with the (value - 1) convention pxa168fb uses, and
   `lcd_readback()` returns what the controller holds so a wrong packing shows
   up in a test.
2. **XNU glue**: an `IOFramebuffer`, left as `HOOK()` points.

| Hook | What it needs from the tree |
|------|-----------------------------|
| `HOOK(IOService)` | `class PXA986Framebuffer : public IOFramebuffer` |
| `HOOK(memory)` | a physically contiguous, uncached framebuffer, reserved by the PE before the VM starts |
| `HOOK(panel)` | the real panel timing (see below) |
| `HOOK(backlight)` | the VX5B3D backlight over I2C — belongs to the I2C driver |

## The one thing that is not known yet: the panel timing

`default_panel` is 800×480, 16 bpp, with **typical** porches for this class of
panel (hbp 46, hfp 210, hsw 20, vbp 23, vfp 22, vsw 10, 33.2 MHz). Those values
are a placeholder. The real ones must be captured from the running Android on
the tablet:

- the panel node in the T110 device tree (`board-goya-display.c`), which
  carries the porch values;
- the DSI PLL registers, which give the pixel clock;
- the VX5B3D bridge initialisation sequence (`Lcd_mipi2lvds_vx5b3d.c`), which
  has to be sent over I2C before the first frame or the screen stays black.

Until those are filled in, the controller can be programmed and the
framebuffer filled, but the panel will most likely not show anything useful.

## Register offsets

The LCD offsets come from the pxa168fb layout, which the T110 kernel uses for
this SoC. The DSI offsets come from the same block family. **Neither has been
verified on the PXA986**: the readback checks in the self-test are there to
catch a mismatch as soon as the driver runs on the tablet.

## Host self-test

    cc -DPXA986_LCD_HOST -I. pxa986_lcd.c tests/pxa986_lcd_test.c -o t && ./t

Covers: framebuffer address/pitch/geometry, the (value - 1) fields, the packed
porch registers, pixel format selection, DSI lane mask and video-mode bits,
readback, enable/disable order, and the RGB565/RGB888 fill helper.
