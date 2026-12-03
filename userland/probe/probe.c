/* A test that cannot end on a black screen.
 *
 * What it does, in order, without ever clearing the screen:
 *   1. a white square in the top-left corner: the code is running at all;
 *   2. a red square next to it: the framebuffer writes land somewhere;
 *   3. reads the LCD controller's own framebuffer address (0xD420B000+0x00F4)
 *      and draws its eight hex digits: that is where the controller really
 *      reads from, which is the one thing we are guessing at;
 *   4. a green square that moves one pixel every second: the CPU is alive and
 *      the screen is live.
 *
 * Nothing is cleared, so every stage leaves its mark: the last square drawn
 * says how far it got.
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
#define FB_PITCH  (FB_WIDTH * 4u)

#define LCD_BASE  0xD420B000u
#define R_GRA_START0  0x00F4u
#define R_GRA_PITCH   0x00FCu
#define R_GRA_HPXL    0x0104u

static volatile uint32_t *fb = (volatile uint32_t *)FB_ADDR;

static inline uint32_t lcd_rd(uint32_t off)
{
    return *(volatile uint32_t *)(LCD_BASE + off);
}

static void put(uint32_t x, uint32_t y, uint32_t colour)
{
    if (x < FB_WIDTH && y < FB_HEIGHT)
        fb[y * (FB_PITCH / 4) + x] = colour;
}

static void box(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t colour)
{
    uint32_t r, c;
    for (r = y; r < y + h; r++)
        for (c = x; c < x + w; c++)
            put(c, r, colour);
}

/* 5x7 font, digits and A-F only: all the hex digits need. */
static const uint8_t hexfont[16][5] = {
    {0x3E,0x51,0x49,0x45,0x3E}, {0x00,0x42,0x7F,0x40,0x00},
    {0x72,0x49,0x49,0x49,0x46}, {0x21,0x41,0x49,0x4D,0x33},
    {0x18,0x14,0x12,0x7F,0x10}, {0x27,0x45,0x45,0x45,0x39},
    {0x3C,0x4A,0x49,0x49,0x31}, {0x41,0x21,0x11,0x09,0x07},
    {0x36,0x49,0x49,0x49,0x36}, {0x46,0x49,0x49,0x29,0x1E},
    {0x7E,0x11,0x11,0x11,0x7E}, {0x7F,0x49,0x49,0x49,0x36},
    {0x3E,0x41,0x41,0x41,0x22}, {0x7F,0x41,0x41,0x41,0x3E},
    {0x7F,0x49,0x49,0x49,0x41}, {0x7F,0x09,0x09,0x09,0x01},
};

static void draw_hex32(uint32_t x, uint32_t y, uint32_t v, uint32_t scale,
                       uint32_t colour)
{
    int i;
    for (i = 7; i >= 0; i--) {
        uint32_t nib = (v >> (i * 4)) & 0xF;
        uint32_t c, r;
        for (c = 0; c < 5; c++)
            for (r = 0; r < 7; r++)
                if (hexfont[nib][c] & (1u << r))
                    box(x + c * scale, y + r * scale, scale, scale, colour);
        x += 6 * scale;
    }
}

int main(void);

/* Fixed name for the assembly entry: exported, so it is never inlined away. */
void c_entry(void)
{
    main();
}

int main(void)
{
    uint32_t here = (uint32_t)(uintptr_t)&main;
    uint32_t fbaddr = lcd_rd(R_GRA_START0);
    uint32_t pitch  = lcd_rd(R_GRA_PITCH);
    uint32_t hpxl   = lcd_rd(R_GRA_HPXL);
    uint32_t n = 0;

    /* 1: white -- running at all. */
    box(8, 8, 64, 64, 0x00FFFFFFu);

    /* 2: red -- writes reach the framebuffer. */
    box(88, 8, 64, 64, 0x00FF0000u);

    /* 3: where the LCD controller reads from, and its geometry. */
    draw_hex32(8, 96, fbaddr, 4, 0x00FFFFFFu);
    draw_hex32(8, 132, pitch, 4, 0x00FFFF00u);
    draw_hex32(8, 168, hpxl, 4, 0x0000FFFFu);
    draw_hex32(8, 204, here, 4, 0x00FF00FFu);

    /* 4: a green square that moves: the CPU and the screen are both alive. */
    for (;;) {
        uint32_t x = 8 + (n % 900);
        box(x, 260, 32, 32, 0x0000FF00u);
        n += 4;
        {
            volatile uint32_t i;
            for (i = 0; i < 4000000u; i++)
                __asm__ volatile("nop");
        }
    }

    return 0;
}
