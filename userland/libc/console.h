#ifndef PXA986_CONSOLE_H
#define PXA986_CONSOLE_H
#include <stdint.h>

/* Move the text cursor. Draws nothing, erases nothing. */
void console_set_cursor(uint32_t x, uint32_t y);

/* Clear the screen to one colour. Avoid it in a test: a clear that lands
 * anywhere other than the framebuffer reads like a crash. */
void console_clear(uint32_t colour);

/* Draw text at the cursor. fg/bg are 32-bit pixel values, scale is the pixel
 * size of one font pixel. Returns len. */
long console_write(const char *buf, unsigned long len, uint32_t fg,
                   uint32_t bg, uint32_t scale);

#endif
