/* Host test: draw the dump into a fake framebuffer, decode it back, and print
 * ASCII art so the glyph shapes can be checked by eye. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fbdraw.h"

static u32 fb[1024 * 600];

static int glyph_at(surf_t *s, u32 x, u32 y)
{
    u32 g;
    for (g = 0; g < 17; g++) {
        int ok = 1; u32 c, r;
        for (c = 0; c < 5 && ok; c++)
            for (r = 0; r < 7 && ok; r++) {
                u32 px = s->base[(y + r * FB_SCALE + FB_SCALE / 2) * s->stride + x + c * FB_SCALE + FB_SCALE / 2];
                if (((fbfont[g][c] >> r) & 1u) != (px != 0)) ok = 0;
            }
        if (ok) return (int)g;
    }
    return -1;
}

int main(void)
{
    surf_t s = { fb, 1024, 1024, 600 };
    u32 vals[10] = { 0x17000000, 0x1000, 0x17000000, 0, 0x1000, 0x02580400,
                     0x12345678, 0x9ABCDEF0, 0x00000000, 0x00110101 };
    u32 labs[10] = { 0xFFFF, 0xFFFE, 0x00F4, 0x00F8, 0x00FC, 0x0104, 0x00C0, 0x00E0, 0x00EC, 0x0190 };
    u32 i, d, bad = 0;

    fb_fill(&s, 0);
    for (i = 0; i < 10; i++) fb_line(&s, i, labs[i], vals[i]);

    /* round trip */
    for (i = 0; i < 10; i++) {
        u32 y = FB_MARGIN + i * FB_LINE_H, lab = 0, val = 0;
        for (d = 0; d < 4; d++) { int g = glyph_at(&s, FB_MARGIN + d * FB_CELL_W, y); if (g < 0 || g > 15) bad++; else lab = lab * 16 + g; }
        if (glyph_at(&s, FB_MARGIN + 4 * FB_CELL_W, y) != 16) bad++;
        for (d = 0; d < 8; d++) { int g = glyph_at(&s, FB_MARGIN + (5 + d) * FB_CELL_W, y); if (g < 0 || g > 15) bad++; else val = val * 16 + g; }
        if (lab != labs[i] || val != vals[i]) { printf("line %u: got %04X:%08X want %04X:%08X\n", i, lab, val, labs[i], vals[i]); bad++; }
    }
    printf("round trip: %s (last row bottom = %u of 600)\n", bad ? "FAIL" : "ok", FB_MARGIN + 10 * FB_LINE_H);

    /* ASCII art of lines 6 and 7 (all 16 hex digits appear) */
    for (i = 6; i < 8; i++) {
        u32 y0 = FB_MARGIN + i * FB_LINE_H, r, x;
        for (r = 0; r < 7; r++) {
            for (x = 0; x < 13 * 6; x++) {
                u32 px = fb[(y0 + r * FB_SCALE + 2) * 1024 + FB_MARGIN + x * FB_SCALE + 2];
                putchar(px ? '#' : ((x % 6) == 5 ? ' ' : '.'));
            }
            putchar('\n');
        }
        putchar('\n');
    }
    return bad ? 1 : 0;
}
