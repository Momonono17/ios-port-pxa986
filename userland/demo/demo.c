/* A demo that shows the userland working, in stages, on the real screen.
 *
 * Stage 1: white band + HI (what was seen on the tablet).
 * Stage 2: the console -- clear, then write text with the C library's own
 *          write(1, ...) name, so what printf will call is already proven.
 * Stage 3: a counter, so a still picture cannot be mistaken for a frozen one.
 *
 * Everything is polling and volatile: no interrupts, no allocator, no libc.
 */
#include <stdint.h>
#include "../libc/console.h"

static void spin(volatile uint32_t n)
{
    while (n--)
        __asm__ volatile("nop");
}

static unsigned long u32_to_dec(uint32_t v, char *out)
{
    char tmp[11];
    unsigned long n = 0, i;

    if (v == 0) {
        out[0] = '0';
        return 1;
    }
    while (v && n < sizeof(tmp)) {
        tmp[n++] = (char)('0' + (v % 10));
        v /= 10;
    }
    for (i = 0; i < n; i++)
        out[i] = tmp[n - 1 - i];
    return n;
}

/* The C library's name for the console. */
long write(int fd, const char *buf, unsigned long len)
{
    (void)fd;
    return console_write(buf, len, 0x00000000u, 0x00FFFFFFu, 3);
}

static unsigned long strlen_(const char *s)
{
    unsigned long n = 0;
    while (s[n])
        n++;
    return n;
}

static void puts_(const char *s)
{
    write(1, s, strlen_(s));
}

int main(void);

/* The assembly entry calls this: a fixed name, exported, so it is never
 * inlined into the loop and the linker always keeps it. */
void c_entry(void)
{
    main();
}

int main(void)
{
    char num[12];
    unsigned long n;
    uint32_t count = 0;

    /* The screen is never cleared: each stage draws in its own band, so the
     * last band drawn says how far the code got. Clearing is what turned a
     * working demo into a black screen. */

    /* Stage 1: the picture that was already seen. */
    console_write("HI", 2, 0x00FFFFFFu, 0x00000000u, 48);
    spin(40000000u);

    /* Stage 2: the console. */
    console_set_cursor(0, 300);
    puts_("PXA986 userland\n");
    puts_("armv7, no libc, no interrupts\n");
    puts_("write(1, ...) reaches the screen\n");
    spin(20000000u);

    /* Stage 3: a counter, proving it is still running. */
    console_set_cursor(0, 450);
    puts_("alive: ");
    for (n = 0;; n++) {
        unsigned long len = u32_to_dec(count, num);
        /* The counter is redrawn at the same place each time, over itself:
         * no clearing, so a stale number is impossible to mistake for a live
         * one -- only a moving one means the CPU is running. */
        console_set_cursor(0, 450);
        puts_("alive: ");
        write(1, num, len);
        write(1, "    ", 4);
        (void)n;
        count++;
        spin(20000000u);
    }

    return 0;
}
