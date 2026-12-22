/* Platform expert bring-up: C entry point of the SC8830 (SM-T113) PE. */
#include "sc8830.h"
#include "types.h"
#include "io.h"
#include "cpu.h"
#include "console.h"
#include "uart.h"
#include "gic.h"
#include "lcd.h"
#include "samsung.h"

extern void pe_vectors(void);
extern u32 pe_boot_r2;
extern void pe_usleep_loops(u32 loops);

#define PE_UART_BAUD   115200u
#define PE_UART_CLOCK  26000000u

static gic_t g_gic;
static u32 g_ticks_seen;

static void set_vbar(void)
{
    __asm__ volatile("mcr p15, 0, %0, c12, c0, 0" :: "r"((u32)(uintptr_t)pe_vectors) : "memory");
    cpu_barrier_isb();
}

static u64 read_cntpct(void)
{
    u32 lo, hi;
    __asm__ volatile("mrrc p15, 0, %0, %1, c14" : "=r"(lo), "=r"(hi));
    return ((u64)hi << 32) | lo;
}

static void delay_ms(u32 ms)
{
    u64 start = read_cntpct();
    u64 ticks = ((u64)SC8830_ARCH_TIMER_HZ / 1000u) * ms;
    while (read_cntpct() - start < ticks)
        cpu_wait_for_interrupt();
}

static uintptr_t probe_console_uart(void)
{
    static const uintptr_t candidates[] = {
        SPRD_UART1_BASE, SPRD_UART0_BASE, SPRD_UART2_BASE
    };
    unsigned i;
    for (i = 0; i < sizeof(candidates) / sizeof(candidates[0]); i++) {
        if (sprd_uart_probe(candidates[i]))
            return candidates[i];
    }
    return SPRD_UART1_BASE;
}

static const char *yes_no(int v) { return v ? "yes" : "NO"; }

void pe_irq_handler(void)
{
    u32 iar = gic_acknowledge(&g_gic);
    u32 irq = iar & 0x3FFu;
    if (irq == SC8830_ARCH_TIMER_PPI)
        g_ticks_seen++;
    if (irq < 1020u)
        gic_end_of_interrupt(&g_gic, iar);
}

void pe_fiq_handler(void)  { pe_puts("FIQ\n"); }
void pe_und_handler(u32 a) { pe_printf("UND at 0x%08x\n", a); for (;;) cpu_wait_for_interrupt(); }
void pe_pab_handler(u32 a) { pe_printf("PAB at 0x%08x\n", a); for (;;) cpu_wait_for_interrupt(); }
void pe_dab_handler(u32 a) { pe_printf("DAB at 0x%08x\n", a); for (;;) cpu_wait_for_interrupt(); }

void pe_main(u32 r0, u32 r1, u32 r2)
{
    uintptr_t uart_base;

    (void)r0;
    (void)r1;
    pe_boot_r2 = r2;

    uart_base = probe_console_uart();
    console_init(uart_base, PE_UART_BAUD, PE_UART_CLOCK);
    set_vbar();

    pe_puts("\n=== SC8830 (SM-T113 goyavewifi) platform expert ===\n");
    pe_printf("UART1 probe: %s (base=0x%08x)\n", yes_no(sprd_uart_probe(uart_base)), (u32)uart_base);

    gic_init(&g_gic, GIC_DIST_BASE, GIC_CPU_BASE);
    gic_cpu_enable(&g_gic, 1);
    pe_printf("GIC-400 lines=%u\n", g_gic.lines);

    pe_printf("LCD probe: %s (fb=0x%08x)\n", yes_no(lcd_probe() == 0), lcd_framebuffer());
    lcd_test_pattern();

    delay_ms(50);
    pe_puts("PE bring-up complete, halting.\n");
    for (;;)
        cpu_wait_for_interrupt();
}
