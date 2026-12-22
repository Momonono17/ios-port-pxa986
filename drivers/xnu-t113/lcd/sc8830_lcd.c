/* Spreadtrum SC8830 DISPC + MIPI DSI framebuffer driver for XNU (SM-T113).
 *
 * Bases: DISPC0 0x20800000, DSI 0x21800000, FB 0x9EEF4000 (1024x600).
 */

#include <stdint.h>

#define SC8830_DISPC_BASE       0x20800000u
#define SC8830_DSI_BASE         0x21800000u
#define SC8830_FB_BASE          0x9EEF4000u
#define SC8830_FB_WIDTH         1024u
#define SC8830_FB_HEIGHT        600u

#define DISPC_CTRL              0x0000u
#define DISPC_SIZE_XY           0x0004u
#define DISPC_OSD_CTRL          0x0070u
#define DISPC_OSD_BASE_ADDR     0x0074u
#define DISPC_OSD_SIZE_XY       0x0078u
#define DISPC_OSD_PITCH         0x0080u

typedef struct {
    uintptr_t dispc_base;
    uintptr_t fb_base;
    uint32_t width;
    uint32_t height;
    uint32_t pitch;
} sc8830_lcd_t;

int sc8830_lcd_init(sc8830_lcd_t *lcd)
{
    uint32_t size_xy;
    lcd->dispc_base = SC8830_DISPC_BASE;
    lcd->fb_base = SC8830_FB_BASE;
    lcd->width = SC8830_FB_WIDTH;
    lcd->height = SC8830_FB_HEIGHT;
    lcd->pitch = SC8830_FB_WIDTH * 4u;

    size_xy = *(volatile uint32_t *)(lcd->dispc_base + DISPC_SIZE_XY);
    if (size_xy == 0u || size_xy == 0xFFFFFFFFu)
        return -1;
    return 0;
}
