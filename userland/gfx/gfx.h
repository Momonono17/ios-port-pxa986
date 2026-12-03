/* Drawing primitives for the userland: the only thing that touches the
 * framebuffer. Everything above it (icons, bars, the launcher) draws through
 * these, so the pixel format stays in one file.
 *
 * The framebuffer was established on the tablet: 0x17000000, 1024x600, 32 bpp,
 * which is what the LCD test and the probe printed.
 */
#ifndef PXA986_GFX_H
#define PXA986_GFX_H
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

/* 0x00RRGGBB, which is what the panel expects in 32 bpp. */
#define RGB(r, g, b)  (((uint32_t)(r) << 16) | ((uint32_t)(g) << 8) | (uint32_t)(b))

void gfx_init(uint32_t *fb, uint32_t w, uint32_t h);
uint32_t gfx_width(void);
uint32_t gfx_height(void);

void gfx_pixel(uint32_t x, uint32_t y, uint32_t colour);
void gfx_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t colour);
void gfx_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t colour);

/* A filled circle, for the dock and the status dots. */
void gfx_disc(uint32_t cx, uint32_t cy, uint32_t r, uint32_t colour);

/* A rounded rectangle: what every iOS control actually looks like. */
void gfx_round_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h,
                    uint32_t r, uint32_t colour);

/* A vertical gradient, used for the wallpaper and the status bar. */
void gfx_gradient(uint32_t x, uint32_t y, uint32_t w, uint32_t h,
                  uint32_t top, uint32_t bottom);

/* Text through the console's 5x7 font, but positioned and scaled freely. */
void gfx_text(uint32_t x, uint32_t y, const char *s, uint32_t fg,
              uint32_t bg, uint32_t scale);

#endif
