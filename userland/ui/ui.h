/* The launcher: what the tablet shows once the userland is up.
 *
 * A home screen with a status bar, a grid of app icons and a dock, drawn with
 * the gfx primitives on the framebuffer the LCD test established. No libc, no
 * allocator, no interrupts: it is a drawing loop, and it has to be readable on
 * a 1024x600 panel.
 *
 * The names are placeholders for what this tablet will actually run: the point
 * of this screen is to prove the drawing path and to give the rest of the
 * userland something to launch into.
 */
#ifndef PXA986_UI_H
#define PXA986_UI_H

#include <stdint.h>

/* Draw the whole home screen once. */
void ui_home_screen(void);

/* Redraw only what changes over time (clock in the status bar). */
void ui_tick(uint32_t seconds_since_boot);

/* Where an icon is, for hit testing later: returns 1 and fills the rectangle
 * for icon `index`, or 0 if there is no such icon. */
int ui_icon_rect(int index, uint32_t *x, uint32_t *y,
                 uint32_t *w, uint32_t *h);

#endif
