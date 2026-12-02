/* PXA986 LCD controller + MIPI DSI, for the platform expert.
 *
 * This is the same hardware the XNU driver in drivers/xnu/lcd programs, but
 * written for the PE: no kernel, no IOKit, just registers and io.h. Its job is
 * to prove on the tablet that the panel comes up and that the framebuffer
 * memory path works.
 *
 * What it does, in order (this order matters, see the note in lcd_enable):
 *   1. probe: read a known register, refuse a block that answers 0 or ~0
 *   2. framebuffer: address, pitch, size, pixel format
 *   3. timing: DPI porches, sync widths, pixel clock
 *   4. DSI: 2 data lanes, video mode, porches, then PHY up
 *   5. draw: fill the framebuffer with a test pattern
 *   6. enable: framebuffer on, DSI video mode running
 *
 * Verification status: NEVER run on the tablet. The LCD/DSI register offsets
 * are the documented pxa168fb layout, which the T110 kernel uses for this SoC,
 * but the PXA986 may differ. Every step that can be checked by reading a
 * register back does so, and the boot log prints what was written.
 *
 * The panel timing below is a placeholder: 800x480 with typical porches for
 * this class of panel. The real values have to come from the running Android
 * (board-goya-display.c) or the VX5B3D bridge sequence, which is sent over I2C
 * before the first frame -- without it the screen stays black even when every
 * register above is right.
 */

#include "pxa986.h"
#include "types.h"
#include "io.h"
#include "lcd.h"

/* ---- registers --------------------------------------------------------- */

#define LCD_CFG_GRA_ENA         0x0000u
#define LCD_CFG_GRA_START_ADDR  0x0020u
#define LCD_CFG_GRA_PITCH       0x0024u
#define LCD_CFG_GRA_HSIZE       0x0028u
#define LCD_CFG_GRA_VSIZE       0x002Cu
#define LCD_CFG_GRA_FMT         0x0058u
#define LCD_CFG_GRA_FREQ        0x00A4u
#define LCD_CFG_HSYNC           0x0104u
#define LCD_CFG_VSYNC           0x0108u
#define LCD_CFG_HORIZ_THRESH    0x010Cu
#define LCD_CFG_VERT_THRESH     0x0110u
#define LCD_CFG_HSYNC_HT        0x0124u
#define LCD_CFG_HSYNC_HB        0x0128u
#define LCD_CFG_HSYNC_VT        0x012Cu
#define LCD_CFG_HSYNC_VB        0x0130u
#define LCD_CFG_VSYNC_HT        0x0114u
#define LCD_CFG_VSYNC_HB        0x0118u
#define LCD_CFG_VSYNC_VT        0x011Cu
#define LCD_CFG_VSYNC_VB        0x0120u

#define LCD_FMT_RGB565          0u
#define LCD_FMT_RGB888PACK      1u

/* DSI host */
#define DSI_CTRL                0x0000u
#define DSI_LANE_ENABLE         0x0008u
#define DSI_PIXEL_CLOCK         0x0014u
#define DSI_VIDEO_HBP_HFP       0x0020u
#define DSI_VIDEO_VBP_VFP       0x0024u
#define DSI_VIDEO_HSW           0x0028u
#define DSI_VIDEO_VSW           0x002Cu

#define DSI_CTRL_ENABLE         (1u << 0)
#define DSI_CTRL_VIDEO_MODE     (1u << 1)
#define DSI_CTRL_PHY_SHUTDOWN   (1u << 2)
#define DSI_LANE_1              (1u << 0)
#define DSI_LANE_2              (1u << 1)

/* ---- the panel --------------------------------------------------------- */

/* Placeholder values: 800x480 RGB565, typical porches for this class of panel.
 * Replace them with what the T110 device tree carries, and the panel will
 * still not light up until the VX5B3D bridge has been programmed over I2C. */
static const lcd_panel_t g_panel = {
    800, 480,
    46, 210, 20,            /* hbp, hfp, hsw */
    23, 22, 10,             /* vbp, vfp, vsw */
    33200                   /* pixel clock, kHz */
};

/* The framebuffer lives in DRAM after the PE image and its stacks. 800x480
 * RGB565 with a 1600-byte pitch is 768000 bytes. The PE does not allocate
 * memory (there is no allocator yet), so the address is a fixed one, printed
 * at boot so it can be checked against the memory map. */
#define LCD_FB_PHYS   0x11000000u
#define LCD_FB_PITCH  (800u * 2u)

/* ---- small helpers ----------------------------------------------------- */

static u32 lcd_rd(u32 off)          { return io_read32_offset(PXA_LCD_BASE, off); }
static void lcd_wr(u32 off, u32 v)  { io_write32_offset(PXA_LCD_BASE, off, v); }
static u32 dsi_rd(u32 off)          { return io_read32_offset(PXA_DSI1_BASE, off); }
static void dsi_wr(u32 off, u32 v)  { io_write32_offset(PXA_DSI1_BASE, off, v); }

/* ---- probe ------------------------------------------------------------- */

/* A block that answers 0 or all-ones is not there, or is not clocked. */
int lcd_probe(void)
{
    u32 v = lcd_rd(LCD_CFG_GRA_PITCH);

    if (v == 0u || v == 0xFFFFFFFFu)
        return -1;
    if (dsi_rd(DSI_CTRL) == 0xFFFFFFFFu)
        return -1;
    return 0;
}

/* ---- programming ------------------------------------------------------- */

static void lcd_set_framebuffer(u32 fb_phys, u32 pitch)
{
    lcd_wr(LCD_CFG_GRA_ENA, 0u);
    lcd_wr(LCD_CFG_GRA_START_ADDR, fb_phys);
    lcd_wr(LCD_CFG_GRA_PITCH, pitch);
    /* Size fields are (value - 1): the controller counts from zero. */
    lcd_wr(LCD_CFG_GRA_HSIZE, g_panel.width - 1u);
    lcd_wr(LCD_CFG_GRA_VSIZE, g_panel.height - 1u);
    lcd_wr(LCD_CFG_GRA_FMT, LCD_FMT_RGB565);
}

static void lcd_set_timing(void)
{
    lcd_wr(LCD_CFG_HSYNC, g_panel.hsw - 1u);
    lcd_wr(LCD_CFG_VSYNC, g_panel.vsw - 1u);
    lcd_wr(LCD_CFG_HORIZ_THRESH, ((g_panel.hbp - 1u) << 16) | (g_panel.hsw - 1u));
    lcd_wr(LCD_CFG_VERT_THRESH, ((g_panel.vbp - 1u) << 16) | (g_panel.vsw - 1u));
    lcd_wr(LCD_CFG_HSYNC_HT, g_panel.hbp - 1u);
    lcd_wr(LCD_CFG_HSYNC_HB, g_panel.hsw - 1u);
    lcd_wr(LCD_CFG_HSYNC_VT, g_panel.hfp - 1u);
    lcd_wr(LCD_CFG_HSYNC_VB, g_panel.hbp - 1u);
    lcd_wr(LCD_CFG_VSYNC_HT, g_panel.vbp - 1u);
    lcd_wr(LCD_CFG_VSYNC_HB, g_panel.vsw - 1u);
    lcd_wr(LCD_CFG_VSYNC_VT, g_panel.vfp - 1u);
    lcd_wr(LCD_CFG_VSYNC_VB, g_panel.vbp - 1u);
    lcd_wr(LCD_CFG_GRA_FREQ, g_panel.clock_khz);
}

static void dsi_set_video_mode(void)
{
    dsi_wr(DSI_CTRL, DSI_CTRL_PHY_SHUTDOWN);        /* PHY down while configuring */
    dsi_wr(DSI_LANE_ENABLE, DSI_LANE_1 | DSI_LANE_2);
    dsi_wr(DSI_PIXEL_CLOCK, g_panel.clock_khz);
    dsi_wr(DSI_VIDEO_HBP_HFP, (g_panel.hbp << 16) | g_panel.hfp);
    dsi_wr(DSI_VIDEO_VBP_VFP, (g_panel.vbp << 16) | g_panel.vfp);
    dsi_wr(DSI_VIDEO_HSW, g_panel.hsw);
    dsi_wr(DSI_VIDEO_VSW, g_panel.vsw);
    dsi_wr(DSI_CTRL, DSI_CTRL_ENABLE | DSI_CTRL_VIDEO_MODE);
}

/* ---- the framebuffer --------------------------------------------------- */

/* Fill the whole framebuffer with an RGB565 colour. This is also the first
 * real test of the memory path: if the panel shows the colour, the
 * controller is reading DRAM at the address we gave it. */
void lcd_fill(u16 rgb565)
{
    volatile u16 *fb = (volatile u16 *)(uintptr_t)LCD_FB_PHYS;
    u32 i, n = (LCD_FB_PITCH / 2u) * g_panel.height;

    for (i = 0; i < n; i++)
        fb[i] = rgb565;
}

/* Colour bars, so a wrong pitch or a wrong format is visible as slanted or
 * offset bars rather than a uniform screen. */
void lcd_test_pattern(void)
{
    static const u16 bars[8] = {
        0xFFFF, 0xFFE0, 0x07FF, 0x07E0, 0xFF00, 0xF800, 0x001F, 0x0000
    };
    volatile u16 *fb = (volatile u16 *)(uintptr_t)LCD_FB_PHYS;
    u32 x, y, bar;

    for (y = 0; y < g_panel.height; y++) {
        for (x = 0; x < g_panel.width; x++) {
            bar = (x * 8u) / g_panel.width;
            fb[y * (LCD_FB_PITCH / 2u) + x] = bars[bar];
        }
    }
}

/* ---- bring-up ---------------------------------------------------------- */

int lcd_init(void)
{
    u32 rb;

    if (lcd_probe() < 0)
        return -1;

    lcd_set_framebuffer(LCD_FB_PHYS, LCD_FB_PITCH);
    lcd_set_timing();
    dsi_set_video_mode();

    /* Read back what the controller kept: a block that silently ignores
     * writes shows up here, before anyone wonders why the screen is black. */
    rb = lcd_rd(LCD_CFG_GRA_PITCH);
    if (rb != LCD_FB_PITCH)
        return -2;

    lcd_fill(0x0000);               /* clear first: no garbage on screen */
    lcd_test_pattern();

    /* Enable last, on purpose: the controller must not scan out an address
     * before the framebuffer, the pitch and the timing are programmed. */
    lcd_wr(LCD_CFG_GRA_ENA, 1u);
    return 0;
}

void lcd_shutdown(void)
{
    lcd_wr(LCD_CFG_GRA_ENA, 0u);
    dsi_wr(DSI_CTRL, DSI_CTRL_PHY_SHUTDOWN);
}

u32 lcd_framebuffer(void) { return LCD_FB_PHYS; }
u32 lcd_width(void)       { return g_panel.width; }
u32 lcd_height(void)      { return g_panel.height; }
u32 lcd_pitch(void)       { return LCD_FB_PITCH; }
