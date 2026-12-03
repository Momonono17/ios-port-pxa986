/* APB timer test for the Tab 3 Lite, started by U-Boot ("fastboot boot").
 * Screen lines (hex):
 *  0: 0001:init result (0 = counter runs, FFFFFFFF = frozen)
 *  1: CCR  2: CER  3: APBC clock reg, read back
 *  4: fast timer ticks in 1 s  (expect 00319750 = 3.25 MHz)
 *  5: slow timer ticks in 1 s  (expect 00008000 = 32768 Hz)
 *  6: seconds elapsed, background toggles each second (heartbeat)
 * Host-built only so far: not verified on hardware. */
#include "fbdraw.h"
#include "pxa986_apbtimer.h"

#define FB_A_ADDR  0x17000000u
#define FB_A_BYTES 0x00258000u

static void clean_range(u32 a, u32 bytes)
{
    u32 p;
    for (p = a & ~31u; p < a + bytes; p += 32)
        __asm__ volatile("mcr p15, 0, %0, c7, c10, 1" :: "r"(p) : "memory");
    __asm__ volatile("mcr p15, 0, %0, c7, c10, 4" :: "r"(0) : "memory");
}

void c_main(void)
{
    apbtmr_t t = { (volatile uint32_t *)PXA986_TIMER_BASE,
                   (volatile uint32_t *)PXA986_APBC_TIMERS, 0, 0 };
    surf_t s = { (volatile u32 *)FB_A_ADDR, 1024u, 1024u, 600u };
    u32 rc, f0, s0, fd = 0, sd = 0, sec = 0, bg = 0;

    rc = (u32)apbtmr_init(&t);
    if (rc == 0) {
        s0 = apbtmr_now_slow(&t); f0 = apbtmr_now_fast(&t);
        apbtmr_delay_us(&t, 1000000u);
        sd = apbtmr_now_slow(&t) - s0; fd = apbtmr_now_fast(&t) - f0;
    }
    for (;;) {
        fb_fill(&s, bg);
        fb_line(&s, 0, 0x0001, rc);
        fb_line(&s, 1, 0x0002, t.base[TMR_CCR >> 2]);
        fb_line(&s, 2, 0x0003, t.base[TMR_CER >> 2]);
        fb_line(&s, 3, 0x0004, *t.apbc);
        fb_line(&s, 4, 0x0005, fd);
        fb_line(&s, 5, 0x0006, sd);
        fb_line(&s, 6, 0x0007, sec);
        clean_range(FB_A_ADDR, FB_A_BYTES);
        if (rc) for (;;) ;
        apbtmr_delay_us(&t, 1000000u);
        sec++; bg = bg ? 0 : 0x00FF0000u;
    }
}
