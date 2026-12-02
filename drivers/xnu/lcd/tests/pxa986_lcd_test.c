/* Host self-test for the PXA986 LCD/DSI driver's register layer.
 *
 * No XNU, no ARM toolchain, no panel: the LCD and DSI blocks are fake
 * register files, so the field packing and the framebuffer programming can be
 * checked here instead of on a black screen.
 *
 * What it checks:
 *   - the framebuffer address, pitch and geometry reach the right registers
 *   - the size fields are written as (value - 1), as the controller expects
 *   - the DPI porch packing for both H and V (high/low halves)
 *   - the pixel format selection for 16 and 24 bits per pixel
 *   - the DSI lane mask and video-mode bits
 *   - readback returns the timing that was written
 *   - the fill helper writes the right bytes for RGB565 and RGB888
 *   - enable/disable order (framebuffer enable last, PHY shutdown on disable)
 *
 * Build: cc -DPXA986_LCD_HOST -I.. pxa986_lcd.c pxa986_lcd_test.c -o t
 */
#include <stdio.h>
#include <string.h>
#include <stdint.h>

#define PXA986_LCD_HOST 1
#include "../pxa986_lcd.c"

#define FAKE_WORDS 0x200

static uint32_t fake_lcd[FAKE_WORDS];
static uint32_t fake_dsi[FAKE_WORDS];

uint32_t lcd_rd(lcd_host_t *h, uint32_t off)
{
    (void)h;
    return fake_lcd[off / 4u];
}

void lcd_wr(lcd_host_t *h, uint32_t off, uint32_t v)
{
    (void)h;
    fake_lcd[off / 4u] = v;
}

uint32_t dsi_rd(lcd_host_t *h, uint32_t off)
{
    (void)h;
    return fake_dsi[off / 4u];
}

void dsi_wr(lcd_host_t *h, uint32_t off, uint32_t v)
{
    (void)h;
    fake_dsi[off / 4u] = v;
}

static int failures;

static void expect(int cond, const char *what)
{
    printf("  %-58s %s\n", what, cond ? "ok" : "FAIL");
    if (!cond)
        failures++;
}

static void fake_reset(void)
{
    memset(fake_lcd, 0, sizeof(fake_lcd));
    memset(fake_dsi, 0, sizeof(fake_dsi));
}

static lcd_host_t make_host(void)
{
    lcd_host_t h;

    memset(&h, 0, sizeof(h));
    h.panel = default_panel;
    return h;
}

int main(void)
{
    lcd_host_t h;
    lcd_panel_t rb;
    uint8_t fb[800 * 2 * 2];

    printf("PXA986 LCD/DSI host self-test\n");

    /* --- framebuffer programming -------------------------------------- */
    fake_reset();
    h = make_host();
    lcd_set_framebuffer(&h, 0x20000000u, 1600u);
    expect(lcd_rd(&h, LCD_CFG_GRA_START_ADDR) == 0x20000000u, "framebuffer address programmed");
    expect(lcd_rd(&h, LCD_CFG_GRA_PITCH) == 1600u, "pitch programmed");
    expect(lcd_rd(&h, LCD_CFG_GRA_HSIZE) == 799u, "horizontal size is width - 1");
    expect(lcd_rd(&h, LCD_CFG_GRA_VSIZE) == 479u, "vertical size is height - 1");
    expect(lcd_rd(&h, LCD_CFG_GRA_FMT) == LCD_FMT_RGB565, "16 bpp selects RGB565");
    expect(h.fb_size == 1600u * 480u, "framebuffer size computed");

    h.panel.bpp = 24;
    lcd_set_framebuffer(&h, 0x20000000u, 2400u);
    expect(lcd_rd(&h, LCD_CFG_GRA_FMT) == LCD_FMT_RGB888PACK, "24 bpp selects packed RGB888");

    /* --- timing ------------------------------------------------------- */
    fake_reset();
    h = make_host();
    lcd_set_timing(&h, &h.panel);
    expect(lcd_rd(&h, LCD_CFG_HSYNC) == h.panel.hsw - 1u, "H sync width - 1");
    expect(lcd_rd(&h, LCD_CFG_VSYNC) == h.panel.vsw - 1u, "V sync width - 1");
    expect(lcd_rd(&h, LCD_CFG_HORIZ_THRESH) == (((h.panel.hbp - 1u) << 16) | (h.panel.hsw - 1u)),
           "H back porch and sync packed in one register");
    expect(lcd_rd(&h, LCD_CFG_VERT_THRESH) == (((h.panel.vbp - 1u) << 16) | (h.panel.vsw - 1u)),
           "V back porch and sync packed in one register");
    expect(lcd_rd(&h, LCD_CFG_HSYNC_VT) == h.panel.hfp - 1u, "H front porch - 1");
    expect(lcd_rd(&h, LCD_CFG_GRA_FREQ) == h.panel.clock_khz, "pixel clock in kHz");

    /* --- readback ----------------------------------------------------- */
    /* The geometry comes from the framebuffer registers, so program them
     * first: a readback of a controller that was never given a size would
     * only report the reset value. */
    lcd_set_framebuffer(&h, 0x20000000u, 1600u);
    expect(lcd_readback(&h, &rb) == 0, "readback succeeds");
    expect(rb.width == h.panel.width && rb.height == h.panel.height, "readback geometry matches");
    expect(rb.hbp == h.panel.hbp && rb.hfp == h.panel.hfp, "readback H porches match");
    expect(rb.vbp == h.panel.vbp && rb.vfp == h.panel.vfp, "readback V porches match");
    expect(rb.hsw == h.panel.hsw && rb.vsw == h.panel.vsw, "readback sync widths match");

    /* --- DSI ---------------------------------------------------------- */
    fake_reset();
    h = make_host();
    dsi_set_video_mode(&h, &h.panel, 2);
    expect(dsi_rd(&h, DSI_LANE_ENABLE) == (DSI_LANE_1 | DSI_LANE_2), "2 lanes enabled");
    expect(dsi_rd(&h, DSI_CTRL) & DSI_CTRL_ENABLE, "DSI enabled");
    expect(dsi_rd(&h, DSI_CTRL) & DSI_CTRL_VIDEO_MODE, "video mode selected");
    expect(!(dsi_rd(&h, DSI_CTRL) & DSI_CTRL_PHY_SHUTDOWN), "PHY not shut down in video mode");
    expect(dsi_rd(&h, DSI_VIDEO_HBP_HFP) == ((h.panel.hbp << 16) | h.panel.hfp),
           "DSI H porches packed");
    expect(dsi_rd(&h, DSI_VIDEO_HSW) == h.panel.hsw, "DSI H sync width");

    /* --- enable / disable --------------------------------------------- */
    fake_reset();
    h = make_host();
    lcd_enable(&h);
    expect(lcd_rd(&h, LCD_CFG_GRA_ENA) == 1u, "enable sets the framebuffer enable bit");
    lcd_disable(&h);
    expect(lcd_rd(&h, LCD_CFG_GRA_ENA) == 0u, "disable clears it");
    expect(dsi_rd(&h, DSI_CTRL) & DSI_CTRL_PHY_SHUTDOWN, "disable shuts the PHY down");

    /* --- fill --------------------------------------------------------- */
    h = make_host();
    memset(fb, 0, sizeof(fb));
    lcd_fill(&h, fb, 4, 0xF800u);           /* red in RGB565 */
    expect(fb[0] == 0x00u && fb[1] == 0xF8u, "RGB565 fill writes little-endian bytes");
    expect(fb[6] == 0x00u && fb[7] == 0xF8u, "RGB565 fill covers every pixel");

    h.panel.bpp = 24;
    memset(fb, 0, sizeof(fb));
    lcd_fill(&h, fb, 1, 0x07E0u);           /* green in RGB565 */
    /* 5-6-5 -> 8-8-8: red 0, green 0x3F << 2 = 0xFC, blue 0 */
    expect(fb[0] == 0x00u && fb[1] == 0xFCu && fb[2] == 0x00u,
           "RGB888 fill expands 5-6-5 to 8-8-8");

    printf("\n%s (%d failure%s)\n", failures ? "SELF-TEST FAILED" : "SELF-TEST OK",
           failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
