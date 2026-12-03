/* First userland program: write on the framebuffer, then stop.
 *
 * No libc, no syscalls, no allocator: this is the smallest thing that proves
 * the chain works -- our code runs on the tablet, it can reach the screen, and
 * it can be built for armv7 from this repository.
 *
 * The framebuffer address and geometry come from what the LCD test established
 * (notes/registres-pxa986.md): U-Boot reserves 0x258000 bytes at 0x17000000,
 * which is 1024x600 at 32 bits per pixel. Both are overridable at build time so
 * a different geometry costs no code change.
 */
#include <stdint.h>

#ifndef FB_ADDR
#define FB_ADDR   0x17000000u
#endif
#ifndef FB_WIDTH
#define FB_WIDTH  1024
#endif
#ifndef FB_HEIGHT
#define FB_HEIGHT 600
#endif
#ifndef FB_BPP
#define FB_BPP    4            /* 32 bits per pixel */
#endif

#define FB_PITCH  (FB_WIDTH * FB_BPP)

/* Pixels are written as 32-bit words. Black and white are the same in every
 * pixel format, so the result is readable whatever the panel expects. */
static void fill_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h,
                      uint32_t colour)
{
    uint32_t row, col;
    volatile uint32_t *fb = (volatile uint32_t *)FB_ADDR;

    if (x >= FB_WIDTH || y >= FB_HEIGHT)
        return;
    if (x + w > FB_WIDTH)
        w = FB_WIDTH - x;
    if (y + h > FB_HEIGHT)
        h = FB_HEIGHT - y;

    for (row = y; row < y + h; row++) {
        volatile uint32_t *line = (volatile uint32_t *)((uint8_t *)fb
                                                        + row * FB_PITCH);
        for (col = x; col < x + w; col++)
            line[col] = colour;
    }
}

/* 5x7 column-encoded glyphs: bit 0 is the top row. */
static const uint8_t glyph_H[5] = { 0x7F, 0x08, 0x08, 0x08, 0x7F };
static const uint8_t glyph_I[5] = { 0x00, 0x41, 0x7F, 0x41, 0x00 };

static void draw_glyph(uint32_t x, uint32_t y, const uint8_t *g, uint32_t scale,
                       uint32_t colour)
{
    uint32_t c, r;
    for (c = 0; c < 5; c++) {
        for (r = 0; r < 7; r++) {
            if (g[c] & (1u << r))
                fill_rect(x + c * scale, y + r * scale, scale, scale, colour);
        }
    }
}

int main(void);

/* Fixed name for the assembly entry: exported, never inlined away. */
void c_entry(void)
{
    main();
}

int main(void)
{
    const uint32_t white = 0xFFFFFFFFu;
    const uint32_t black = 0x00000000u;
    uint32_t scale = 16;

    /* A white band across the middle, then "HI" in black on it: unmistakable,
     * and readable even if the pixel format is wrong. */
    fill_rect(0, FB_HEIGHT / 2 - 8 * scale, FB_WIDTH, 16 * scale, white);
    draw_glyph(FB_WIDTH / 2 - 12 * scale, FB_HEIGHT / 2 - 4 * scale,
               glyph_H, scale, black);
    draw_glyph(FB_WIDTH / 2 + 2 * scale, FB_HEIGHT / 2 - 4 * scale,
               glyph_I, scale, black);

    for (;;)
        __asm__ volatile("wfi");

    return 0;
}
