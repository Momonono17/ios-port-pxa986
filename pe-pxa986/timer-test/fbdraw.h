/* Tiny framebuffer drawing: filled blocks and hex digits. No libc, no state.
 * Pixels are written as 32-bit words. Black (0) and white (0xFFFFFFFF) look
 * the same in every pixel format, so the text is readable whatever the format. */
#ifndef FBDRAW_H
#define FBDRAW_H

typedef unsigned int u32;
typedef unsigned char u8;

typedef struct {
    volatile u32 *base;
    u32 stride;     /* words per row */
    u32 w, h;       /* drawable area, in words and rows */
} surf_t;

/* 5x7 hex font, one byte per column, bit 0 = top row. Index 16 is ':'. */
static const u8 fbfont[17][5] = {
    {0x3E,0x51,0x49,0x45,0x3E}, {0x00,0x42,0x7F,0x40,0x00},
    {0x72,0x49,0x49,0x49,0x46}, {0x21,0x41,0x49,0x4D,0x33},
    {0x18,0x14,0x12,0x7F,0x10}, {0x27,0x45,0x45,0x45,0x39},
    {0x3C,0x4A,0x49,0x49,0x31}, {0x41,0x21,0x11,0x09,0x07},
    {0x36,0x49,0x49,0x49,0x36}, {0x46,0x49,0x49,0x29,0x1E},
    {0x7C,0x12,0x11,0x12,0x7C}, {0x7F,0x49,0x49,0x49,0x36},
    {0x3E,0x41,0x41,0x41,0x22}, {0x7F,0x41,0x41,0x41,0x3E},
    {0x7F,0x49,0x49,0x49,0x41}, {0x7F,0x09,0x09,0x09,0x01},
    {0x00,0x00,0x14,0x00,0x00}
};

#define FB_SCALE   6u                 /* one font pixel = 6x6 screen words */
#define FB_CELL_W  (6u * FB_SCALE)    /* glyph + 1 column gap */
#define FB_LINE_H  (9u * FB_SCALE + 2u) /* 7 rows + gap, a little extra */
#define FB_MARGIN  20u

static void fb_fill(surf_t *s, u32 color)
{
    u32 y, x;
    for (y = 0; y < s->h; y++)
        for (x = 0; x < s->w; x++)
            s->base[y * s->stride + x] = color;
}

static void fb_block(surf_t *s, u32 x, u32 y, u32 n, u32 color)
{
    u32 i, j;
    for (j = 0; j < n && y + j < s->h; j++)
        for (i = 0; i < n && x + i < s->w; i++)
            s->base[(y + j) * s->stride + x + i] = color;
}

static void fb_glyph(surf_t *s, u32 x, u32 y, u32 g)
{
    u32 c, r;
    for (c = 0; c < 5; c++)
        for (r = 0; r < 7; r++)
            if ((fbfont[g][c] >> r) & 1u)
                fb_block(s, x + c * FB_SCALE, y + r * FB_SCALE, FB_SCALE, 0xFFFFFFFFu);
}

static void fb_hex(surf_t *s, u32 x, u32 y, u32 val, u32 digits)
{
    u32 d;
    for (d = 0; d < digits; d++)
        fb_glyph(s, x + d * FB_CELL_W, y, (val >> (4u * (digits - 1u - d))) & 15u);
}

/* One line: 4 hex digits (label), a colon, 8 hex digits (value). */
static void fb_line(surf_t *s, u32 line, u32 label, u32 value)
{
    u32 y = FB_MARGIN + line * FB_LINE_H;
    fb_hex(s, FB_MARGIN, y, label, 4);
    fb_glyph(s, FB_MARGIN + 4u * FB_CELL_W, y, 16);
    fb_hex(s, FB_MARGIN + 5u * FB_CELL_W, y, value, 8);
}

#endif
