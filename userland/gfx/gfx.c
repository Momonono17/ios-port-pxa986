/* The framebuffer primitives. One file owns the pixel format: everything above
 * draws in 0x00RRGGBB and this translates once.
 *
 * No libc, no allocator, no interrupts: plain stores to the framebuffer U-Boot
 * reserved at 0x17000000.
 */
#include "gfx.h"
#include "../libc/font5x7.h"

static uint32_t *fb_base = (uint32_t *)FB_ADDR;
static uint32_t fb_w = FB_WIDTH;
static uint32_t fb_h = FB_HEIGHT;

void gfx_init(uint32_t *fb, uint32_t w, uint32_t h)
{
    fb_base = fb;
    fb_w = w;
    fb_h = h;
}

uint32_t gfx_width(void)  { return fb_w; }
uint32_t gfx_height(void) { return fb_h; }

void gfx_pixel(uint32_t x, uint32_t y, uint32_t colour)
{
    if (x < fb_w && y < fb_h)
        fb_base[y * fb_w + x] = colour;
}

void gfx_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t colour)
{
    uint32_t i, j;

    if (x >= fb_w || y >= fb_h)
        return;
    if (x + w > fb_w) w = fb_w - x;
    if (y + h > fb_h) h = fb_h - y;

    for (j = 0; j < h; j++) {
        uint32_t *row = fb_base + (y + j) * fb_w + x;
        for (i = 0; i < w; i++)
            row[i] = colour;
    }
}

void gfx_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t colour)
{
    gfx_fill(x, y, w, 1, colour);
    gfx_fill(x, y + h - 1, w, 1, colour);
    gfx_fill(x, y, 1, h, colour);
    gfx_fill(x + w - 1, y, 1, h, colour);
}

void gfx_disc(uint32_t cx, uint32_t cy, uint32_t r, uint32_t colour)
{
    int32_t dy;

    for (dy = -(int32_t)r; dy <= (int32_t)r; dy++) {
        /* Half-width of the row: the integer square root of r^2 - dy^2. */
        int32_t rem = (int32_t)(r * r) - dy * dy;
        int32_t dx = 0;

        if (rem <= 0)
            continue;
        while ((dx + 1) * (dx + 1) <= rem)
            dx++;
        gfx_fill((uint32_t)((int32_t)cx - dx), (uint32_t)((int32_t)cy + dy),
                 (uint32_t)(2 * dx + 1), 1, colour);
    }
}

/* One rounded corner: for each row inside the radius, skip the pixels that
 * fall outside the circle. Cheap, and it is what makes a rectangle look like
 * a control instead of a box. */
static void corner(uint32_t x, uint32_t y, uint32_t r, uint32_t colour,
                   int right, int bottom)
{
    uint32_t i, j;

    for (j = 0; j < r; j++) {
        for (i = 0; i < r; i++) {
            int32_t dx = (int32_t)(r - i);
            int32_t dy = (int32_t)(r - j);
            if (dx * dx + dy * dy > (int32_t)(r * r)) {
                uint32_t px = right ? x + i : x + r - 1 - i;
                uint32_t py = bottom ? y + j : y + r - 1 - j;
                gfx_pixel(px, py, colour);
            }
        }
    }
}

void gfx_round_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h,
                    uint32_t r, uint32_t colour)
{
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;

    gfx_fill(x + r, y, w - 2 * r, h, colour);            /* middle */
    gfx_fill(x, y + r, r, h - 2 * r, colour);            /* left */
    gfx_fill(x + w - r, y + r, r, h - 2 * r, colour);    /* right */

    corner(x, y, r, colour, 0, 0);
    corner(x + w - r, y, r, colour, 1, 0);
    corner(x, y + h - r, r, colour, 0, 1);
    corner(x + w - r, y + h - r, r, colour, 1, 1);
}

void gfx_gradient(uint32_t x, uint32_t y, uint32_t w, uint32_t h,
                  uint32_t top, uint32_t bottom)
{
    uint32_t j;

    for (j = 0; j < h; j++) {
        /* Blend top -> bottom one row at a time. */
        uint32_t t = (h > 1) ? (j * 255u) / (h - 1) : 0;
        uint32_t rt = (top >> 16) & 0xFF, gt = (top >> 8) & 0xFF, bt = top & 0xFF;
        uint32_t rb = (bottom >> 16) & 0xFF, gb = (bottom >> 8) & 0xFF, bb = bottom & 0xFF;
        uint32_t r = (rt * (255 - t) + rb * t) / 255;
        uint32_t g = (gt * (255 - t) + gb * t) / 255;
        uint32_t b = (bt * (255 - t) + bb * t) / 255;

        gfx_fill(x, y + j, w, 1, RGB(r, g, b));
    }
}

void gfx_text(uint32_t x, uint32_t y, const char *s, uint32_t fg,
              uint32_t bg, uint32_t scale)
{
    if (scale == 0)
        scale = 1;

    for (; *s; s++) {
        unsigned char ch = (unsigned char)*s;
        const uint8_t *g;
        uint32_t c, r;

        if (ch == '\n') {
            x = 0;
            y += (FONT_H + 1) * scale;
            continue;
        }
        if (ch < 0x20 || ch > 0x7F)
            ch = '?';

        g = font5x7[ch - 0x20];
        for (c = 0; c < FONT_W; c++) {
            for (r = 0; r < FONT_H; r++) {
                uint32_t on = g[c] & (1u << r);
                gfx_fill(x + c * scale, y + r * scale, scale, scale,
                         on ? fg : bg);
            }
        }
        x += (FONT_W + 1) * scale;
    }
}
