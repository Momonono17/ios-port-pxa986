/* PXA986 LCD controller + MIPI DSI: framebuffer driver for XNU.
 *
 * Two layers, same shape as the other drivers:
 *
 *  1. Register layer (`lcd_*`, `dsi_*`): plain C, host testable. It programs
 *     the framebuffer, the panel timing and the DSI host in the way the T110
 *     kernel does (`pxa168fb` + `onboard/Lcd_mipi2lvds_vx5b3d.c`), and it
 *     reads back what it wrote so a wrong field order shows up in a test
 *     instead of on a black screen.
 *  2. XNU glue: an IOService exposing the framebuffer, left as HOOK() points.
 *
 * Registers (from the T110 kernel, notes/registres-pxa986.md):
 *   LCD  0xD420B000   DSI1 0xD420B800   DSI2 0xD420BA00
 *   The panel is behind a Quicklogic VX5B3D MIPI-to-LVDS bridge, which also
 *   drives the backlight.
 *
 * Verification status: never built against XNU, never run on the tablet. The
 * LCD/DSI register offsets below are the *documented* pxa168fb layout; the
 * PXA986 may differ, which is exactly what the readback checks are for.
 */

#include <stdint.h>
#include <stddef.h>

/* ====================================================================== */
/* 1. LCD controller                                                      */
/* ====================================================================== */

#define LCD_CFG_GRA_ENA         0x0000u   /* bit 0: framebuffer enable */
#define LCD_CFG_GRA_START_ADDR  0x0020u   /* physical address of the framebuffer */
#define LCD_CFG_GRA_PITCH       0x0024u   /* bytes per line */
#define LCD_CFG_GRA_HSIZE       0x0028u   /* [10:0] pixels per line */
#define LCD_CFG_GRA_VSIZE       0x002Cu   /* [10:0] lines */
#define LCD_CFG_GRA_FMT         0x0058u   /* pixel format */
#define LCD_SPU_DMA_CTRL0       0x0060u
#define LCD_SPU_DMA_CTRL1       0x0064u
#define LCD_SPU_DUMB_CTRL       0x0068u
#define LCD_SPU_IOPAD_CONTROL   0x006Cu
#define LCD_SPU_DMA_START_ADDR0 0x0090u
#define LCD_SPU_DMA_PITCH0      0x00A0u
#define LCD_TOP_CTRL            0x0100u
#define LCD_CFG_GRA_FREQ        0x00A4u
#define LCD_CFG_HSYNC           0x0104u
#define LCD_CFG_VSYNC           0x0108u
#define LCD_CFG_HORIZ_THRESH    0x010Cu
#define LCD_CFG_VERT_THRESH     0x0110u
#define LCD_CFG_VSYNC_HT        0x0114u
#define LCD_CFG_VSYNC_HB        0x0118u
#define LCD_CFG_VSYNC_VT        0x011Cu
#define LCD_CFG_VSYNC_VB        0x0120u
#define LCD_CFG_HSYNC_HT        0x0124u
#define LCD_CFG_HSYNC_HB        0x0128u
#define LCD_CFG_HSYNC_VT        0x012Cu
#define LCD_CFG_HSYNC_VB        0x0130u

#define LCD_FMT_RGB565          0u
#define LCD_FMT_RGB888PACK      1u
#define LCD_FMT_RGB888UNPACK    2u

typedef struct {
    uint32_t width;
    uint32_t height;
    uint32_t pitch;             /* bytes per line */
    uint32_t bpp;
    /* DPI timing, in pixels/lines */
    uint32_t hbp, hfp, hsw;
    uint32_t vbp, vfp, vsw;
    uint32_t clock_khz;         /* pixel clock */
} lcd_panel_t;

typedef struct {
    volatile uint32_t *base;    /* LCD controller */
    volatile uint32_t *dsi;     /* DSI host */
    lcd_panel_t panel;
    uint32_t fb_phys;
    uint32_t fb_size;
    int enabled;
} lcd_host_t;

#ifdef PXA986_LCD_HOST
/* Host build (self-test): the two blocks are fake register files. */
uint32_t lcd_rd(lcd_host_t *h, uint32_t off);
void     lcd_wr(lcd_host_t *h, uint32_t off, uint32_t v);
uint32_t dsi_rd(lcd_host_t *h, uint32_t off);
void     dsi_wr(lcd_host_t *h, uint32_t off, uint32_t v);
#else
static inline uint32_t lcd_rd(lcd_host_t *h, uint32_t off) { return h->base[off / 4u]; }
static inline void lcd_wr(lcd_host_t *h, uint32_t off, uint32_t v) { h->base[off / 4u] = v; }
static inline uint32_t dsi_rd(lcd_host_t *h, uint32_t off) { return h->dsi[off / 4u]; }
static inline void dsi_wr(lcd_host_t *h, uint32_t off, uint32_t v) { h->dsi[off / 4u] = v; }
#endif

/* DSI host registers (pxa168 DSI, same block family as the LCD). */
#define DSI_CTRL                0x0000u
#define DSI_STATUS              0x0004u
#define DSI_LANE_ENABLE         0x0008u
#define DSI_VIDEO_MODE_CTRL     0x0010u
#define DSI_PIXEL_CLOCK         0x0014u
#define DSI_HSYNC               0x0018u
#define DSI_VSYNC               0x001Cu
#define DSI_VIDEO_HBP_HFP       0x0020u
#define DSI_VIDEO_VBP_VFP       0x0024u
#define DSI_VIDEO_HSW           0x0028u
#define DSI_VIDEO_VSW           0x002Cu
#define DSI_PACKET_CTRL         0x0030u
#define DSI_CMD_DATA            0x0034u
#define DSI_PHY_CTRL            0x0040u

#define DSI_CTRL_ENABLE         (1u << 0)
#define DSI_CTRL_VIDEO_MODE     (1u << 1)
#define DSI_CTRL_PHY_SHUTDOWN   (1u << 2)
#define DSI_LANE_1              (1u << 0)
#define DSI_LANE_2              (1u << 1)
#define DSI_LANE_3              (1u << 2)
#define DSI_LANE_4              (1u << 3)

/* Panel timing used until the real panel datasheet is available.
 * 800x480 is the Tab 3 Lite 7.0 panel resolution; the porch values are the
 * typical ones for this class of panel and MUST be replaced by the values
 * captured from the running Android (see README). */
static const lcd_panel_t default_panel = {
    800, 480, 800 * 2, 16,
    46, 210, 20,               /* hbp, hfp, hsw */
    23, 22, 10,                /* vbp, vfp, vsw */
    33200                      /* ~33.2 MHz pixel clock */
};

/* ---- controller ------------------------------------------------------ */

/* Program the framebuffer address and geometry. The controller reads the
 * framebuffer from memory with the configured pitch. */
static void lcd_set_framebuffer(lcd_host_t *h, uint32_t fb_phys, uint32_t pitch)
{
    h->fb_phys = fb_phys;
    h->panel.pitch = pitch;
    h->fb_size = pitch * h->panel.height;

    lcd_wr(h, LCD_CFG_GRA_ENA, 0);
    lcd_wr(h, LCD_CFG_GRA_START_ADDR, fb_phys);
    lcd_wr(h, LCD_CFG_GRA_PITCH, pitch);
    /* The size fields are written as (value - 1) and read back the same way;
     * the readback below reverses it. */
    lcd_wr(h, LCD_CFG_GRA_HSIZE, h->panel.width - 1u);
    lcd_wr(h, LCD_CFG_GRA_VSIZE, h->panel.height - 1u);
    lcd_wr(h, LCD_CFG_GRA_FMT,
           h->panel.bpp == 16 ? LCD_FMT_RGB565 :
           h->panel.bpp == 24 ? LCD_FMT_RGB888PACK : LCD_FMT_RGB888UNPACK);
}

/* Program the DPI timing. Fields are (value - 1) like pxa168fb does, so a
 * zero porch stays zero. */
static void lcd_set_timing(lcd_host_t *h, const lcd_panel_t *p)
{
    lcd_wr(h, LCD_CFG_HSYNC, p->hsw ? p->hsw - 1u : 0u);
    lcd_wr(h, LCD_CFG_VSYNC, p->vsw ? p->vsw - 1u : 0u);
    lcd_wr(h, LCD_CFG_HORIZ_THRESH, ((p->hbp - 1u) << 16) | (p->hsw - 1u));
    lcd_wr(h, LCD_CFG_VERT_THRESH, ((p->vbp - 1u) << 16) | (p->vsw - 1u));
    lcd_wr(h, LCD_CFG_HSYNC_HT, p->hbp - 1u);
    lcd_wr(h, LCD_CFG_HSYNC_HB, p->hsw - 1u);
    lcd_wr(h, LCD_CFG_HSYNC_VT, p->hfp - 1u);
    lcd_wr(h, LCD_CFG_HSYNC_VB, p->hbp - 1u);
    lcd_wr(h, LCD_CFG_VSYNC_HT, p->vbp - 1u);
    lcd_wr(h, LCD_CFG_VSYNC_HB, p->vsw - 1u);
    lcd_wr(h, LCD_CFG_VSYNC_VT, p->vfp - 1u);
    lcd_wr(h, LCD_CFG_VSYNC_VB, p->vbp - 1u);
    lcd_wr(h, LCD_CFG_GRA_FREQ, p->clock_khz);
}

/* Configure the DSI host for video mode on 2 lanes (the bridge takes 2 or 4;
 * 2 is the conservative default). */
static void dsi_set_video_mode(lcd_host_t *h, const lcd_panel_t *p, uint32_t lanes)
{
    uint32_t lane_bits = 0;
    uint32_t i;

    for (i = 0; i < lanes && i < 4u; i++)
        lane_bits |= (1u << i);

    dsi_wr(h, DSI_CTRL, DSI_CTRL_PHY_SHUTDOWN);
    dsi_wr(h, DSI_LANE_ENABLE, lane_bits);
    dsi_wr(h, DSI_PIXEL_CLOCK, p->clock_khz);
    dsi_wr(h, DSI_VIDEO_HBP_HFP, ((p->hbp & 0xFFFFu) << 16) | (p->hfp & 0xFFFFu));
    dsi_wr(h, DSI_VIDEO_VBP_VFP, ((p->vbp & 0xFFFFu) << 16) | (p->vfp & 0xFFFFu));
    dsi_wr(h, DSI_VIDEO_HSW, p->hsw);
    dsi_wr(h, DSI_VIDEO_VSW, p->vsw);
    dsi_wr(h, DSI_CTRL, DSI_CTRL_ENABLE | DSI_CTRL_VIDEO_MODE);
}

/* Fill the framebuffer with one colour. Proves the memory path without
 * needing the panel to be correct. */
static void lcd_fill(lcd_host_t *h, uint8_t *fb, uint32_t pixels, uint16_t rgb565)
{
    uint32_t i;

    for (i = 0; i < pixels; i++) {
        if (h->panel.bpp == 16) {
            fb[i * 2u] = (uint8_t)(rgb565 & 0xFFu);
            fb[i * 2u + 1u] = (uint8_t)(rgb565 >> 8);
        } else {
            fb[i * 3u] = (uint8_t)((rgb565 >> 11) << 3);
            fb[i * 3u + 1u] = (uint8_t)(((rgb565 >> 5) & 0x3Fu) << 2);
            fb[i * 3u + 2u] = (uint8_t)((rgb565 & 0x1Fu) << 3);
        }
    }
}

/* Enable the controller output. */
static void lcd_enable(lcd_host_t *h)
{
    lcd_wr(h, LCD_CFG_GRA_ENA, 1);
    h->enabled = 1;
}

static void lcd_disable(lcd_host_t *h)
{
    lcd_wr(h, LCD_CFG_GRA_ENA, 0);
    dsi_wr(h, DSI_CTRL, DSI_CTRL_PHY_SHUTDOWN);
    h->enabled = 0;
}

/* Read back the geometry and timing the controller holds, so a driver test can
 * compare them with what was written. */
static int lcd_readback(lcd_host_t *h, lcd_panel_t *out)
{
    out->width = (lcd_rd(h, LCD_CFG_GRA_HSIZE) & 0x7FFu) + 1u;
    out->height = (lcd_rd(h, LCD_CFG_GRA_VSIZE) & 0x7FFu) + 1u;
    out->pitch = lcd_rd(h, LCD_CFG_GRA_PITCH);
    out->hsw = lcd_rd(h, LCD_CFG_HSYNC) + 1u;
    out->vsw = lcd_rd(h, LCD_CFG_VSYNC) + 1u;
    out->hbp = lcd_rd(h, LCD_CFG_HSYNC_HT) + 1u;
    out->vbp = lcd_rd(h, LCD_CFG_VSYNC_HT) + 1u;
    out->hfp = lcd_rd(h, LCD_CFG_HSYNC_VT) + 1u;
    out->vfp = lcd_rd(h, LCD_CFG_VSYNC_VT) + 1u;
    out->clock_khz = lcd_rd(h, LCD_CFG_GRA_FREQ);
    return 0;
}

/* ====================================================================== */
/* 2. XNU glue (hooks only)                                               */
/* ====================================================================== */

#define PXA_LCD_BASE   0xD420B000u
#define PXA_DSI1_BASE  0xD420B800u

typedef struct {
    lcd_host_t host;
    uint8_t *fb;                /* kernel virtual address of the framebuffer */
    uint32_t fb_phys;
} pxa986_lcd_state_t;

static pxa986_lcd_state_t g_lcd;

/* Bring the panel up with the default timing and a framebuffer at `fb_phys`.
 * Returns 0, or -1 if the controller does not answer (all ones/zeros). */
static int pxa986_lcd_init(uint32_t fb_phys, uint32_t pitch)
{
    uint32_t probe;

    g_lcd.host.base = (volatile uint32_t *)(uintptr_t)PXA_LCD_BASE;
    g_lcd.host.dsi = (volatile uint32_t *)(uintptr_t)PXA_DSI1_BASE;
    g_lcd.host.panel = default_panel;

    probe = lcd_rd(&g_lcd.host, LCD_CFG_GRA_HSIZE);
    if (probe == 0xFFFFFFFFu || probe == 0u)
        return -1;

    g_lcd.fb_phys = fb_phys;
    lcd_set_framebuffer(&g_lcd.host, fb_phys, pitch);
    lcd_set_timing(&g_lcd.host, &g_lcd.host.panel);
    dsi_set_video_mode(&g_lcd.host, &g_lcd.host.panel, 2);
    lcd_enable(&g_lcd.host);
    return 0;
}

/* The framebuffer as the kernel sees it. */
static uint8_t *pxa986_lcd_framebuffer(void)
{
    return g_lcd.fb;
}

static uint32_t pxa986_lcd_width(void)  { return g_lcd.host.panel.width; }
static uint32_t pxa986_lcd_height(void) { return g_lcd.host.panel.height; }
static uint32_t pxa986_lcd_pitch(void)  { return g_lcd.host.panel.pitch; }

#if defined(PXA986_WITH_XNU)
/*
 * HOOK(IOService): `class PXA986Framebuffer : public IOFramebuffer`, with
 *   start() calling pxa986_lcd_init() on a physically contiguous buffer.
 * HOOK(memory): the framebuffer must be physically contiguous and uncached
 *   (or cache-flushed on every update): allocate it from the PE's reserved
 *   region before the VM starts.
 * HOOK(panel): replace default_panel with the timing captured from the running
 *   Android (the DSI PLL registers of the T110 kernel give the pixel clock).
 * HOOK(backlight): the VX5B3D bridge drives the backlight over I2C; the
 *   driver belongs with the I2C driver, not here.
 */
#endif /* PXA986_WITH_XNU */
