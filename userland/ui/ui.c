/* The home screen, drawn once with the gfx layer.
 *
 * Layout, in the panel's own pixels (1024x600):
 *
 *   0..40        status bar   (time on the left, signal and battery right)
 *   40..470      icon grid    4 columns x 3 rows, 3x3 rounded tiles
 *   470..600     dock         a translucent-looking bar with 4 icons
 *
 * Everything is drawn with gfx_round_rect/gfx_disc/gfx_text, so a change here
 * cannot break the pixel format: that lives in gfx.c alone.
 */
#include "ui.h"
#include "../gfx/gfx.h"

#define STATUS_H   40
#define DOCK_H     130
#define GRID_TOP   60
#define ICON        72
#ifndef FB_WIDTH
#define FB_WIDTH  1024
#endif
#define ICON_GAP_X 110
#define ICON_GAP_Y 120
/* The grid is centred on the panel: four icons and their gaps span
 * 3*110 + 72 = 402 px, so the first icon starts at (1024 - 402) / 2. */
#define ICON_X0   ((FB_WIDTH - (3 * ICON_GAP_X + ICON)) / 2)

/* iOS 9's own palette, close enough to read as the same design language. */
#define C_BG_TOP   RGB(0x1B, 0x3A, 0x6B)
#define C_BG_BOT   RGB(0x0A, 0x16, 0x2B)
#define C_STATUS   RGB(0x0E, 0x1C, 0x33)
#define C_WHITE    RGB(0xFF, 0xFF, 0xFF)
#define C_TEXT     RGB(0xE8, 0xEE, 0xF7)
#define C_DOCK     RGB(0x24, 0x33, 0x4D)
#define C_DOT      RGB(0x4C, 0xD9, 0x64)

struct app {
    const char *name;
    uint32_t    colour;
    /* A one-letter mark instead of an icon: no image decoder yet, and a
     * letter reads better than a grey square. */
    char        mark;
};

static const struct app apps[] = {
    { "Messages", RGB(0x34, 0xC7, 0x59), 'M' },
    { "Mail",     RGB(0x1E, 0x90, 0xFF), '@' },
    { "Photos",   RGB(0xFF, 0x9F, 0x0A), 'P' },
    { "Camera",   RGB(0x55, 0x5A, 0x66), 'C' },
    { "Music",    RGB(0xFF, 0x2D, 0x55), 'N' },
    { "Safari",   RGB(0x0A, 0x84, 0xFF), 'S' },
    { "Settings", RGB(0x8E, 0x8E, 0x93), 'G' },
    { "Clock",    RGB(0x1C, 0x1C, 0x1E), 'T' },
    { "Notes",    RGB(0xFF, 0xD6, 0x0A), 'N' },
    { "Maps",     RGB(0x30, 0xB0, 0x6E), 'A' },
    { "Calendar", RGB(0xFF, 0x3B, 0x30), 'D' },
    { "Files",    RGB(0x0A, 0x84, 0xFF), 'F' },
};

static const struct app dock[] = {
    { "Phone",   RGB(0x34, 0xC7, 0x59), 'T' },
    { "Mail",    RGB(0x1E, 0x90, 0xFF), '@' },
    { "Safari",  RGB(0x0A, 0x84, 0xFF), 'S' },
    { "Music",   RGB(0xFF, 0x2D, 0x55), 'N' },
};

#define N_APPS ((int)(sizeof(apps) / sizeof(apps[0])))
#define N_DOCK ((int)(sizeof(dock) / sizeof(dock[0])))

/* Two digits, no printf: the status bar needs a clock and that is all. */
static void two_digits(uint32_t v, char *out)
{
    if (v > 99) v = 99;
    out[0] = (char)('0' + (v / 10) % 10);
    out[1] = (char)('0' + v % 10);
    out[2] = 0;
}

static void status_bar(void)
{
    gfx_fill(0, 0, gfx_width(), STATUS_H, C_STATUS);

    /* Signal bars, battery, and the time -- the three things a status bar is
     * for. Drawn from the right edge so they stay put whatever the width. */
    gfx_text(16, 14, "PXA986", C_TEXT, C_STATUS, 2);

    gfx_text(gfx_width() - 150, 14, "100%", C_TEXT, C_STATUS, 2);
    gfx_round_rect(gfx_width() - 60, 16, 40, 18, 4, C_TEXT);
    gfx_fill(gfx_width() - 56, 20, 28, 10, C_DOT);

    /* Signal: four bars of increasing height. */
    {
        uint32_t i;
        for (i = 0; i < 4; i++)
            gfx_fill(gfx_width() - 240 + i * 12, 32 - (i + 1) * 5,
                     8, (i + 1) * 5, C_TEXT);
    }
}

static void icon(uint32_t x, uint32_t y, const struct app *a)
{
    char mark[2];

    gfx_round_rect(x, y, ICON, ICON, 16, a->colour);

    /* The letter, centred by hand: 5x7 at scale 6 is 30x42. */
    mark[0] = a->mark;
    mark[1] = 0;
    gfx_text(x + (ICON - 5 * 6) / 2, y + (ICON - 7 * 6) / 2, mark,
             C_WHITE, a->colour, 6);

    /* The name under the tile, centred by its length. */
    {
        const char *s = a->name;
        uint32_t len = 0, tw;

        while (s[len])
            len++;
        tw = len * 6 * 2;               /* 5 wide + 1 space, scale 2 */
        gfx_text(x + (ICON - tw) / 2, y + ICON + 8, s, C_TEXT, C_BG_BOT, 2);
    }
}

void ui_home_screen(void)
{
    int i;
    uint32_t gx, gy;

    /* Wallpaper: a gradient, so the screen cannot be mistaken for a failed
     * clear (which is what a flat colour looks like when it lands wrong). */
    gfx_gradient(0, STATUS_H, gfx_width(), gfx_height() - STATUS_H - DOCK_H,
                 C_BG_TOP, C_BG_BOT);
    gfx_fill(0, gfx_height() - DOCK_H, gfx_width(), DOCK_H, C_BG_BOT);

    status_bar();

    for (i = 0; i < N_APPS && i < 12; i++) {
        gx = ICON_X0 + (uint32_t)(i % 4) * ICON_GAP_X;
        gy = GRID_TOP + (uint32_t)(i / 4) * ICON_GAP_Y;
        icon(gx, gy, &apps[i]);
    }

    /* Dock: a lighter bar with a rounded top, and its icons. */
    gfx_round_rect(40, gfx_height() - DOCK_H + 20,
                   gfx_width() - 80, DOCK_H - 30, 20, C_DOCK);
    for (i = 0; i < N_DOCK; i++) {
        uint32_t x = 160 + (uint32_t)i * ((gfx_width() - 320) / (N_DOCK - 1));
        icon(x, gfx_height() - DOCK_H + 40, &dock[i]);
    }

    /* The home indicator: iOS 9's thin line at the bottom. */
    gfx_fill(gfx_width() / 2 - 120, gfx_height() - 8, 240, 4, C_TEXT);
}

void ui_tick(uint32_t seconds_since_boot)
{
    /* Only the clock changes, and only once a minute: redrawing the whole
     * screen every second would flicker on a panel with no vblank sync yet. */
    static uint32_t last_minute = 0xFFFFFFFFu;
    uint32_t minute = seconds_since_boot / 60;
    char hh[3], mm[3];
    uint32_t x = gfx_width() / 2 - 40;

    if (minute == last_minute)
        return;
    last_minute = minute;

    /* Count from 09:41, the time Apple's own screenshots use, so a still
     * picture is recognisably a mock-up and not a claim about the RTC. */
    two_digits(9 + (minute / 60) % 12, hh);
    two_digits(minute % 60, mm);

    gfx_fill(x, 10, 90, 24, C_STATUS);
    gfx_text(x, 14, hh, C_TEXT, C_STATUS, 2);
    gfx_text(x + 32, 14, ":", C_TEXT, C_STATUS, 2);
    gfx_text(x + 42, 14, mm, C_TEXT, C_STATUS, 2);
}

int ui_icon_rect(int index, uint32_t *x, uint32_t *y,
                 uint32_t *w, uint32_t *h)
{
    if (index < 0 || index >= N_APPS || index >= 12)
        return 0;
    *x = ICON_X0 + (uint32_t)(index % 4) * ICON_GAP_X;
    *y = GRID_TOP + (uint32_t)(index / 4) * ICON_GAP_Y;
    *w = ICON;
    *h = ICON;
    return 1;
}
