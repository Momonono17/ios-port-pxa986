/* A console: write() and friends, on the framebuffer.
 *
 * This is the piece the C library needs before it can do anything at all --
 * printf ends up in write(1, ...). Here it draws on the screen the LCD test
 * established (0x17000000, 1024x600, 32 bpp), with a 5x7 font.
 *
 * No dependency on libc: the whole point is to be the layer *under* it.
 */
#include <stdint.h>
#include <stddef.h>

#ifndef FB_ADDR
#define FB_ADDR   0x17000000u
#endif
#ifndef FB_WIDTH
#define FB_WIDTH  1024
#endif
#ifndef FB_HEIGHT
#define FB_HEIGHT 600
#endif
#define FB_PITCH  (FB_WIDTH * 4u)

/* The 5x7 font, shared with the UI (see font5x7.h). */
#include "font5x7.h"

#define CELL_W    (FONT_W + 1)
#define CELL_H    (FONT_H + 1)

static uint32_t cursor_x, cursor_y;

static void fill_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h,
                      uint32_t colour)
{
    uint32_t row, col;
    for (row = y; row < y + h && row < FB_HEIGHT; row++) {
        volatile uint32_t *line =
            (volatile uint32_t *)(FB_ADDR + row * FB_PITCH);
        for (col = x; col < x + w && col < FB_WIDTH; col++)
            line[col] = colour;
    }
}

void console_set_cursor(uint32_t x, uint32_t y)
{
    cursor_x = x;
    cursor_y = y;
}

void console_clear(uint32_t colour)
{
    fill_rect(0, 0, FB_WIDTH, FB_HEIGHT, colour);
    cursor_x = cursor_y = 0;
}

static void put_glyph(const uint8_t *g, uint32_t scale, uint32_t colour)
{
    uint32_t c, r;
    for (c = 0; c < FONT_W; c++)
        for (r = 0; r < FONT_H; r++)
            if (g[c] & (1u << r))
                fill_rect(cursor_x + c * scale, cursor_y + r * scale,
                          scale, scale, colour);
}

/* The console's own write: what a C library's write(1, ...) will call. */
long console_write(const char *buf, unsigned long len, uint32_t fg,
                   uint32_t bg, uint32_t scale)
{
    unsigned long i;
    (void)bg;                   /* the background is whatever is already there */
    if (scale == 0)
        scale = 2;

    for (i = 0; i < len; i++) {
        unsigned char ch = (unsigned char)buf[i];

        if (ch == '\n') {
            cursor_x = 0;
            cursor_y += CELL_H * scale;
            continue;
        }
        if (ch == '\r') {
            cursor_x = 0;
            continue;
        }
        if (ch < 0x20 || ch > 0x7F)
            ch = '?';

        if (cursor_x + FONT_W * scale > FB_WIDTH) {
            cursor_x = 0;
            cursor_y += CELL_H * scale;
        }
        if (cursor_y + FONT_H * scale > FB_HEIGHT)
            break;

        put_glyph(font5x7[ch - 0x20], scale, fg);
        cursor_x += CELL_W * scale;
    }
    return (long)len;
}
