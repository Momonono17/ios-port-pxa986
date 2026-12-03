/* The launcher, as a freestanding program: draw the home screen, then keep the
 * clock alive.
 *
 * No libc, no interrupts, no allocator. The loop below only redraws the clock
 * once a minute, so a frozen screen means a frozen CPU -- which is exactly what
 * you want to be able to tell on a tablet with no serial console.
 */
#include <stdint.h>
#include "ui.h"
#include "../gfx/gfx.h"

/* Roughly one second at 1 GHz with no timer access from here: the point is to
 * advance the clock, not to keep exact time. The PE owns real time. */
static void delay_approx_second(void)
{
    volatile uint32_t n = 40000000u;
    while (n--)
        ;
}

void c_entry(void)
{
    uint32_t seconds = 0;

    gfx_init((uint32_t *)FB_ADDR, FB_WIDTH, FB_HEIGHT);
    ui_home_screen();
    ui_tick(0);

    for (;;) {
        delay_approx_second();
        seconds++;
        ui_tick(seconds);
    }
}
