/* Spreadtrum SC8830 DISPC / bootloader framebuffer for the platform expert. */

#include "sc8830.h"
#include "types.h"
#include "io.h"
#include "lcd.h"

#define DISPC_CTRL          0x0000u
#define DISPC_SIZE_XY       0x0004u
#define DISPC_OSD_CTRL      0x0070u
#define DISPC_OSD_BASE_ADDR 0x0074u
#define DISPC_OSD_SIZE_XY   0x0078u
#define DISPC_OSD_PITCH     0x0080u

#define LCD_FB_PHYS         SC8830_FB_BASE
#define LCD_WIDTH           1024u
#define LCD_HEIGHT          600u
#define LCD_PITCH           (LCD_WIDTH * 2u)

int lcd_probe(void)
{
    u32 v = io_read32_offset(SPRD_LCDC_BASE, DISPC_SIZE_XY);
    if (v == 0x00000000u || v == 0xFFFFFFFFu)
        return -1;
    return 0;
}

int lcd_init(void)
{
    if (lcd_probe() != 0)
        return -1;
    return 0;
}

void lcd_shutdown(void)
{
    /* Leave bootloader framebuffer intact for diagnostics. */
}

void lcd_fill(u16 rgb565)
{
    volatile u16 *fb = (volatile u16 *)(uintptr_t)LCD_FB_PHYS;
    u32 i;
    for (i = 0; i < LCD_WIDTH * LCD_HEIGHT; i++)
        fb[i] = rgb565;
}

void lcd_test_pattern(void)
{
    volatile u16 *fb = (volatile u16 *)(uintptr_t)LCD_FB_PHYS;
    u32 x, y;
    for (y = 0; y < LCD_HEIGHT; y++) {
        for (x = 0; x < LCD_WIDTH; x++) {
            u16 c = (x < LCD_WIDTH / 3) ? 0xF800u :
                    (x < (2 * LCD_WIDTH) / 3) ? 0x07E0u : 0x001Fu;
            fb[y * LCD_WIDTH + x] = c;
        }
    }
}

u32 lcd_framebuffer(void) { return LCD_FB_PHYS; }
u32 lcd_width(void)       { return LCD_WIDTH; }
u32 lcd_height(void)      { return LCD_HEIGHT; }
u32 lcd_pitch(void)       { return LCD_PITCH; }
