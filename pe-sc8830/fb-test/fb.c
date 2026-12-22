/* Framebuffer test for the Tab 3 Lite, started by U-Boot ("fastboot boot").
 *
 * 1. Cycle three solid colours over the memory U-Boot reserved for the screen
 *    (FDT reserved region 0x17000000, 0x258000 bytes = 1024*600*4). If the
 *    screen changes colour, that is the framebuffer.
 * 2. Read the real LCD controller registers (offsets from the T110 kernel,
 *    drivers/video/pxa168fb.h) and print them on screen, as hex, on both the
 *    reserved region and the address the controller reports.
 *
 * Nothing here is verified on hardware yet: that is what the test is for. */
#include "fbdraw.h"

#define LCD_BASE        0xD420B000u
#define FB_A_ADDR       0x17000000u
#define FB_A_BYTES      0x00258000u

/* Registers, T110 kernel pxa168fb.h */
#define R_DMA_START_Y0  0x00C0u
#define R_DMA_PITCH_YC  0x00E0u
#define R_DMA_HPXL_VLN  0x00ECu
#define R_GRA_START0    0x00F4u
#define R_GRA_START1    0x00F8u
#define R_GRA_PITCH     0x00FCu
#define R_GRA_HPXL_VLN  0x0104u
#define R_DMA_CTRL0     0x0190u

static inline u32 rd(u32 off) { return *(volatile u32 *)(LCD_BASE + off); }

/* Clean the data cache by address: harmless if it is already off. */
static void clean_range(u32 a, u32 bytes)
{
    u32 p;
    for (p = a & ~31u; p < a + bytes; p += 32)
        __asm__ volatile("mcr p15, 0, %0, c7, c10, 1" :: "r"(p) : "memory");
    __asm__ volatile("mcr p15, 0, %0, c7, c10, 4" :: "r"(0) : "memory");
}

/* Delay by reading an LCD register over and over: each read is a bus access
 * with a fixed latency, so the delay does not depend on the caches and needs
 * no special CPU feature. */
#ifndef DELAY_READS
#define DELAY_READS 20000000u       /* a second or so per colour */
#endif
static void delay(void)
{
    u32 i, x = 0;
    for (i = 0; i < DELAY_READS; i++)
        x += rd(R_GRA_START0);
    __asm__ volatile("" :: "r"(x));
}

static int sane(u32 addr, u32 pitch, u32 lines)
{
    u32 end;
    if (addr < 0x00100000u || addr > 0x3E000000u) return 0;
    if (pitch < 1024u || pitch > 8192u || (pitch & 3u)) return 0;
    if (lines < 200u || lines > 2048u) return 0;
    end = addr + pitch * lines;
    if (end > 0x3F000000u) return 0;
    if (addr < 0x30200000u && end > 0x30000000u) return 0;   /* our own image and stack */
    return 1;
}

static void dump(surf_t *s, u32 chosen, u32 pitch_used, const u32 *r)
{
    fb_fill(s, 0);
    fb_line(s, 0, 0xFFFF, chosen);
    fb_line(s, 1, 0xFFFE, pitch_used);
    fb_line(s, 2, R_GRA_START0, r[0]);
    fb_line(s, 3, R_GRA_START1, r[1]);
    fb_line(s, 4, R_GRA_PITCH,  r[2]);
    fb_line(s, 5, R_GRA_HPXL_VLN, r[3]);
    fb_line(s, 6, R_DMA_START_Y0, r[4]);
    fb_line(s, 7, R_DMA_PITCH_YC, r[5]);
    fb_line(s, 8, R_DMA_HPXL_VLN, r[6]);
    fb_line(s, 9, R_DMA_CTRL0, r[7]);
}

void c_main(void)
{
    static const u32 colours[3] = { 0xF800F800u, 0x07E007E0u, 0x001F001Fu };
    u32 r[8], k, b = 0, pitch_used = 4096u, lines = 600u;
    volatile u32 *A = (volatile u32 *)FB_A_ADDR;
    surf_t sa, sb;

    /* Stage 1: solid colours on the reserved region. */
    for (k = 0; k < 3; k++) {
        u32 i;
        for (i = 0; i < FB_A_BYTES / 4u; i++) A[i] = colours[k];
        clean_range(FB_A_ADDR, FB_A_BYTES);
        delay();
    }

    /* Stage 2: ask the controller where it scans from. */
    r[0] = rd(R_GRA_START0);  r[1] = rd(R_GRA_START1);
    r[2] = rd(R_GRA_PITCH);   r[3] = rd(R_GRA_HPXL_VLN);
    r[4] = rd(R_DMA_START_Y0); r[5] = rd(R_DMA_PITCH_YC);
    r[6] = rd(R_DMA_HPXL_VLN); r[7] = rd(R_DMA_CTRL0);

    if (sane(r[0], r[2] & 0xFFFFu, r[3] >> 16)) {
        b = r[0]; pitch_used = r[2] & 0xFFFFu; lines = r[3] >> 16;
    } else if (sane(r[4], r[5] & 0xFFFFu, r[6] >> 16)) {
        b = r[4]; pitch_used = r[5] & 0xFFFFu; lines = r[6] >> 16;
    }

    sa.base = A; sa.stride = pitch_used / 4u; sa.w = sa.stride < 1024u ? sa.stride : 1024u; sa.h = 600u;
    while (sa.h && sa.stride * sa.h * 4u > FB_A_BYTES) sa.h--;   /* stay inside the reserved region */
    dump(&sa, b, pitch_used, r);
    clean_range(FB_A_ADDR, FB_A_BYTES);

    if (b && b != FB_A_ADDR) {
        sb.base = (volatile u32 *)b; sb.stride = pitch_used / 4u;
        sb.w = sb.stride < 1024u ? sb.stride : 1024u; sb.h = lines < 600u ? lines : 600u;
        dump(&sb, b, pitch_used, r);
        clean_range(b, pitch_used * lines);
    }

    for (;;)
        ;
}
