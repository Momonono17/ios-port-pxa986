/* Host test for the time base: the register layer runs against a fake
 * peripheral base, so a wrong field, a wrong prescaler or a divide that
 * overflows fails here instead of on a tablet that has no console.
 *
 * Build:  cc -DPXA986_TIMER_HOST -Iinclude -Itests tests/timer_host.c drivers/timer.c
 */
#include <stdio.h>
#include <stdint.h>
#include "timer.h"
#include "host_shim.h"

static unsigned char fake_regs[0x1000];
static uint64_t fake_counter;
static int fake_frozen;

uint32_t host_readl(uintptr_t addr)
{
    uint32_t off = (uint32_t)(addr - (uintptr_t)fake_regs);
    /* A real counter never holds still: each read of the low word advances it
     * by one, which is also what makes timer_init() able to tell a working
     * timer from a wrong base address. */
    if (off == 0x000 && !fake_frozen)
        fake_counter++;
    if (off == 0x000)
        return (uint32_t)(fake_counter & 0xFFFFFFFFu);
    if (off == 0x004)
        return (uint32_t)(fake_counter >> 32);
    if (off >= 0x1000)
        return 0xDEADBEEFu;      /* a wrong base shows up as a wrong read */
    return *(uint32_t *)(fake_regs + off);
}

void host_writel(uint32_t v, uintptr_t addr)
{
    uint32_t off = (uint32_t)(addr - (uintptr_t)fake_regs);
    if (off < 0x1000)
        *(uint32_t *)(fake_regs + off) = v;
}

static void advance_us(unsigned long us)
{
    fake_counter += (uint64_t)us * (TIMER_FREQ_HZ / 1000000u);
}

/* The fake must count while timer_init() is running, like the real one. */
static int fake_running;

uint32_t host_readl(uintptr_t addr);

#define CHECK(cond, msg) do { \
    if (!(cond)) { printf("FAIL: %s\n", msg); failures++; } \
    else printf("  ok   %s\n", msg); \
} while (0)

int main(void)
{
    int failures = 0;
    uintptr_t base = (uintptr_t)fake_regs;

    printf("timer host test\n");

    /* A counter that does not move means the base is wrong: time is then
     * reported as 0 rather than as a wrong value. */
    fake_frozen = 1;
    fake_counter = 500;
    timer_init(base);
    CHECK(timer_now_us() == 0, "a frozen global timer reports no time");

    /* A counting timer gives a usable time base. */
    fake_frozen = 0;
    fake_counter = 0;
    timer_init(base);
    advance_us(1000);
    CHECK(timer_now_us() == 1000, "1 ms reads back as 1000 us");
    advance_us(499000);
    CHECK(timer_now_us() == 500000, "500 ms reads back as 500000 us");

    /* The tick: 10 ms with a /256 prescaler at 500 MHz is 19531.25 -> 19531. */
    timer_start_tick(10000);
    {
        uint32_t ctrl = *(uint32_t *)(fake_regs + 0x608);
        uint32_t load = *(uint32_t *)(fake_regs + 0x600);
        CHECK(ctrl & 1u, "the private timer is enabled");
        CHECK(ctrl & 2u, "it auto-reloads");
        CHECK(ctrl & 4u, "its interrupt is enabled");
        CHECK(((ctrl >> 8) & 0xFFu) == 0xFFu, "the prescaler is 256");
        CHECK(load == 19531, "a 10 ms tick loads 19531");
    }

    /* The interrupt: status set, claimed once, counter up. The driver does
     * not clear the status (the hardware keeps it set while it runs), so the
     * fake holds it too, like the real thing. */
    *(uint32_t *)(fake_regs + 0x60C) = 1;
    CHECK(timer_handle_irq() == 1, "the tick interrupt is claimed");
    CHECK(timer_tick_count() == 1, "the tick counter went up");

    /* With the tick stopped, the same pending status must not count. */
    timer_stop_tick();
    CHECK(timer_handle_irq() == 0, "a stopped tick is not claimed");

    CHECK((*(uint32_t *)(fake_regs + 0x608) & 1u) == 0, "the tick stops");

    /* A tick of 0 must not load a zero count (which would fire forever). */
    timer_start_tick(0);
    CHECK(*(uint32_t *)(fake_regs + 0x600) != 0, "a zero tick still loads");

    printf("%s (%d failure%s)\n", failures ? "FAILED" : "SELF-TEST OK",
           failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
