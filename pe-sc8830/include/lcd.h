/* LCD + DSI for the platform expert: framebuffer and colour bars.
 *
 * The panel is behind a Quicklogic VX5B3D MIPI-to-LVDS bridge, which must be
 * programmed over I2C before the first frame; without it the screen stays
 * black even when every register is right. That part comes with the I2C
 * driver.
 */
#ifndef PXA986_LCD_H
#define PXA986_LCD_H

#include "types.h"

typedef struct {
    u32 width;
    u32 height;
    u32 hbp, hfp, hsw;      /* horizontal back porch, front porch, sync width */
    u32 vbp, vfp, vsw;      /* vertical, same */
    u32 clock_khz;          /* pixel clock */
} lcd_panel_t;

/* 0 on success, -1 if the block does not answer, -2 if it did not keep the
 * pitch that was written (wrong base, not clocked, or a different layout). */
int lcd_probe(void);
int lcd_init(void);
void lcd_shutdown(void);

/* Draw into the framebuffer at LCD_FB_PHYS. */
void lcd_fill(u16 rgb565);
void lcd_test_pattern(void);

u32 lcd_framebuffer(void);
u32 lcd_width(void);
u32 lcd_height(void);
u32 lcd_pitch(void);

#endif
