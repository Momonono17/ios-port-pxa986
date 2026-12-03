/* Platform expert bring-up: the C entry point of the PXA986 PE.
 *
 * Boot order, and why:
 *   1. early console  -- without it nothing else can be reported
 *   2. vectors        -- VBAR before any fault can happen
 *   3. CPU discovery  -- PERIPHBASE, core id, timer frequency
 *   4. timers         -- a clock, so timeouts and delays are real
 *   5. GIC + ICU      -- interrupt routing, kept masked until a driver asks
 *   6. probe          -- read the SoC blocks the port depends on and report
 *                        which of the addresses in notes/registres-pxa986.md
 *                        actually answer on this tablet
 * Nothing here assumes the notes are right: every address is probed and the
 * result is printed, so a wrong note shows up as a failed line at boot
 * instead of a hang. */
#include "pxa986.h"
#include "types.h"
#include "io.h"
#include "cpu.h"
#include "console.h"
#include "uart.h"
#include "a9mpcore.h"
#include "gic.h"
#include "icu.h"
#include "pxa986_apbtimer.h"
#include "lcd.h"
#include "samsung.h"
#include "timer.h"
#include "pxa986_apbtimer.h"

extern void pe_vectors(void);
extern u32 pe_boot_r2;      /* what the bootloader left in r2, saved by start.S */
extern void pe_usleep_loops(u32 loops);

/* UART baud and clock are not known yet. 57600 with a 14.7456 MHz UART clock
 * is the T110 bootloader default; both are printed so they can be corrected
 * from a single serial capture. */
#define PE_UART_BAUD     57600u
#define PE_UART_CLOCK    14745600u
#define PE_UART_PROBE_BAUD 115200u

static gic_t g_gic;
static uintptr_t g_periphbase;
static u32 g_ticks_seen;
static u64 g_timer_hz;
static int g_irq_ready;

static void set_vbar(void)
{
    __asm__ volatile("mcr p15, 0, %0, c12, c0, 0" :: "r"((u32)(uintptr_t)pe_vectors) : "memory");
    cpu_barrier_isb();
}

static void delay_ms(u32 ms)
{
    if (g_timer_hz) {
        u64 start = a9_gtimer_read(g_periphbase);
        u64 ticks = (g_timer_hz / 1000u) * ms;

        while (a9_gtimer_read(g_periphbase) - start < ticks)
            cpu_wait_for_interrupt();
    } else {
        pe_usleep_loops(ms * 1000u);
    }
}

/* Find a UART that answers among the candidates in the notes. */
static uintptr_t probe_console_uart(void)
{
    static const uintptr_t candidates[] = {
        PXA_UART1_BASE, PXA_UART2_BASE, PXA_UART0_BASE
    };
    unsigned i;

    for (i = 0; i < sizeof(candidates) / sizeof(candidates[0]); i++) {
        if (pxa_uart_probe(candidates[i]))
            return candidates[i];
    }
    return PXA_UART1_BASE;      /* fall back to the most likely one */
}

static const char *yes_no(int v) { return v ? "yes" : "NO"; }

/* Bring the display up and report what it answered. Kept last in the boot
 * order: everything it needs (clocks reported by APMU, memory, console) is
 * already known, and a black screen is then the only thing left to explain. */
static void bring_up_display(void)
{
    int rc = lcd_init();

    if (rc == 0) {
        console_printf("lcd: up, %ux%u, framebuffer @%x pitch %u\n",
                       lcd_width(), lcd_height(), lcd_framebuffer(), lcd_pitch());
        console_puts("lcd: colour bars drawn\n");
        return;
    }
    if (rc == -1)
        console_puts("lcd: no answer at 0xD420B000 (not clocked, or wrong base)\n");
    else
        console_printf("lcd: pitch did not stick (read back %x, wrote %u)\n",
                       io_read32_offset(PXA_LCD_BASE, 0x24u), lcd_pitch());
    console_puts("lcd: panel left off\n");
}

/* What the SM-T110 bootloader handed over. A Samsung logo followed by a
 * reset means the bootloader did not consider the kernel up; the two things
 * it looks for are the ATAG list and the second stage it loaded at
 * 0x10F00000. Report both, and call the second stage when it is there. */
static void boot_handover(void)
{
    samsung_boot_info_t info;

    console_printf("boot: r2=%x\n", pe_boot_r2);
    samsung_set_tags(pe_boot_r2);

    if (samsung_check_tags(&info))
        console_printf("boot: atags ok, mem %x+%x serial %x\n",
                       info.mem_start, info.mem_size, info.serial);
    else
        console_puts("boot: no atag list\n");

    if (samsung_second_stage_present()) {
        console_puts("boot: second stage at 0x10F00000, calling it\n");
        if (samsung_run_second_stage(pe_boot_r2) == 0)
            console_puts("boot: second stage returned\n");
    } else {
        console_puts("boot: no second stage at 0x10F00000\n");
    }
}

static void probe_soc(void)
{
    u32 lcd_id = io_read32_offset(PXA_LCD_BASE, 0x00u);
    u32 sdh0   = io_read32_offset(PXA_SDH0_BASE, 0x40u);   /* SDHCI "present state" */
    u32 apmu   = io_read32_offset(PXA_APMU_BASE, 0x00u);
    u32 timer0 = io_read32_offset(PXA_TIMER0_BASE, 0x00u);
    u32 timer1 = io_read32_offset(PXA_TIMER1_BASE, 0x00u);
    u32 icu    = icu_read_cause(PXA_ICU_BASE, 0);

    console_printf("probe: LCD[%x]=%x SDH0[40]=%x APMU[0]=%x TMR0[0]=%x TMR1[0]=%x ICU[0]=%x\n",
                   (u32)PXA_LCD_BASE, lcd_id, sdh0, apmu, timer0, timer1, icu);
    console_printf("probe: LCD %s, SDH0 %s, APMU %s, TMR0 %s, TMR1 %s, ICU %s\n",
                   yes_no(lcd_id != 0 && lcd_id != 0xFFFFFFFFu),
                   yes_no(sdh0 != 0xFFFFFFFFu),
                   yes_no(apmu != 0xFFFFFFFFu),
                   yes_no(timer0 != 0xFFFFFFFFu),
                   yes_no(timer1 != 0xFFFFFFFFu),
                   yes_no(icu != 0xFFFFFFFFu));
}

/* Print every candidate UART's LSR so the debug one can be identified from a
 * single capture on any port. */
static void probe_uarts(void)
{
    static const struct { const char *name; uintptr_t base; } u[] = {
        { "UART0", PXA_UART0_BASE },
        { "UART1", PXA_UART1_BASE },
        { "UART2", PXA_UART2_BASE },
    };
    unsigned i;

    for (i = 0; i < sizeof(u) / sizeof(u[0]); i++) {
        console_printf("  %s @%x LSR=%x %s\n", u[i].name, (u32)u[i].base,
                       io_read32_offset(u[i].base, UART_LSR),
                       pxa_uart_probe(u[i].base) ? "(uart)" : "(no answer)");
    }
}

/* Weak default handlers: a driver overrides them by defining its own. */
void pe_irq_handler(void *frame)
{
    u32 irq;

    (void)frame;
    if (!g_irq_ready)
        return;

    for (;;) {
        irq = gic_acknowledge(&g_gic);
        if (irq >= 1020u)
            break;

        if (irq == PXA_GIC_ICU_CASCADE) {
            int src = icu_acknowledge(PXA_ICU_BASE);

            if (src >= 0)
                console_printf("irq: icu %d\n", src);
        } else if (irq == 29u) {
            /* A9 private timer: the time base's tick. It clears its own
             * status, so a tick that is not running is a no-op rather than a
             * lost interrupt. */
            if (timer_handle_irq()) {
                g_ticks_seen++;
                if ((g_ticks_seen % 100u) == 0)
                    console_printf("tick %u  t=%u us\n",
                                   (u32)timer_tick_count(),
                                   (u32)timer_now_us());
            }
        } else {
            console_printf("irq: gic %u\n", irq);
        }
        gic_end_of_interrupt(&g_gic, irq);
    }
}

void pe_fiq_handler(void *frame)
{
    (void)frame;
    console_puts("\nFATAL: fiq\n");
    cpu_halt();
}

void pe_undefined_handler(void *frame)
{
    (void)frame;
    console_puts("\nFATAL: undefined instruction\n");
    cpu_halt();
}

void pe_abort_handler(void *frame, u32 fault_pc)
{
    u32 dfar, dfsr;

    (void)frame;
    __asm__ volatile("mrc p15, 0, %0, c6, c0, 0" : "=r"(dfar));
    __asm__ volatile("mrc p15, 0, %0, c5, c0, 0" : "=r"(dfsr));
    console_printf("\nFATAL: abort at pc=%x dfar=%x dfsr=%x\n", fault_pc, dfar, dfsr);
    cpu_halt();
}

void pe_svc_handler(void *frame)
{
    (void)frame;
    console_puts("\nFATAL: unexpected svc\n");
    cpu_halt();
}

void cpu_halt(void)
{
    /* Spin, never WFI: this runs after a fault, and the instruction that
     * halted must not be the one the memory holds -- a reset here would
     * destroy the message that was just printed. */
    cpu_irq_disable();
    for (;;)
        ;
}

void pe_main(void)
{
    /* Written with a raw store, before any printf and before the console
     * exists: if the UART is silent for another reason, this marker is still
     * in memory for a debugger. It also gives a breakpoint target that runs
     * before every other line of C. */
    uintptr_t uart_base;

    *(volatile u32 *)0x10000000u = 0x50450001u;   /* "PE" + stage 1 */

    set_vbar();

    /* First, before anything can hang: what did the bootloader hand over? */
    /* The first thing the port must show. It goes out before the probe, on
     * every candidate UART, because a silent port is otherwise ambiguous:
     * either no UART answered, or one answered and the console is misconfigured
     * after that. One raw character on each settles it. */
    console_early(PXA_UART1_BASE);
    console_puts("\r\nPE>uart1\r\n");
    console_early(PXA_UART2_BASE);
    console_puts("\r\nPE>uart2\r\n");
    console_early(PXA_UART0_BASE);
    console_puts("\r\nPE>uart0\r\n");

    uart_base = probe_console_uart();
    console_early(uart_base);
    console_puts("\r\nPXA986 platform expert\r\n");
    boot_handover();

    console_init(uart_base, PE_UART_BAUD, PE_UART_CLOCK);
    console_printf("console: uart @%x baud %u clk %u divisor %u\n",
                   (u32)uart_base, PE_UART_BAUD, PE_UART_CLOCK, pxa_uart_last_divisor());

    g_periphbase = cpu_read_periphbase();
    console_printf("cpu: id=%x periphbase=%x ctr=%x\n",
                   cpu_read_id(), g_periphbase, cpu_read_ctr());

    a9_scu_init(g_periphbase);
    a9_gtimer_init(g_periphbase);
    /* No CNTFRQ here: the Generic Timer does not exist on a Cortex-A9 and the
     * read is an undefined instruction. Measure the A9 global timer against the
     * APB timer (3.25 MHz, checked on the tablet) over 10 ms instead. */
    {
        apbtmr_t apb = { (volatile u32 *)PXA986_TIMER_BASE,
                         (volatile u32 *)PXA986_APBC_TIMERS, 0, 0 };
        console_printf("apb timer: init %d\n", apbtmr_init(&apb));
        u64 g0 = a9_gtimer_read(g_periphbase);
        apbtmr_delay_us(&apb, 10000u);
        u64 g1 = a9_gtimer_read(g_periphbase);
        g_timer_hz = (g1 - g0) * 100u;      /* 10 ms -> Hz, no division */
        console_printf("cpu: cores=%u a9 timer %u Hz (assumed %u)\n",
                       a9_scu_cpu_count(g_periphbase), (u32)g_timer_hz, (u32)TIMER_FREQ_HZ);
    }

    /* The time base first, so every later message can be timed. */
    timer_init(g_periphbase);

    gic_init(&g_gic, g_periphbase + 0x1000u, g_periphbase + 0x0100u);
    console_printf("gic: %u lines\n", g_gic.lines);
    icu_init(PXA_ICU_BASE);
    gic_set_target_cpu0(&g_gic, PXA_GIC_ICU_CASCADE);
    gic_enable_irq(&g_gic, PXA_GIC_ICU_CASCADE);
    gic_cpu_enable(&g_gic, 1);
    g_irq_ready = 1;
    cpu_irq_enable();

    console_puts("uarts:\n");
    probe_uarts();
    probe_soc();
    bring_up_display();

    /* Where this code actually runs, and what it was linked for. U-Boot loads
     * the kernel at 0x30000800 while the image is linked at 0x10008000: every
     * absolute address is then wrong unless the code is position independent,
     * and a wrong write is a reset with no message. Printing both settles it. */
    {
        u32 here = (u32)(uintptr_t)&pe_main;
        /* The link address is whatever the Makefile asked for; comparing the
         * runtime address with it is the only honest test of "was this image
         * loaded where it was built to run". */
        extern char pe_link_addr[];
        u32 linked = (u32)(uintptr_t)pe_link_addr;

        console_printf("pe: running at %x, linked for %x\n", here, linked);
        if ((here & 0xFFF00000u) != (linked & 0xFFF00000u))
            console_puts("pe: WARNING loaded away from its link address\n");
    }

    /* The tick: the private timer. This is the first thing that keeps running
     * after bring-up, and it is what tells a live kernel from a hung one on a
     * tablet with no console: the tick count prints every 100 ticks. */
    console_printf("timer: t0=%u us\n", (u32)timer_now_us());
    gic_enable_irq(&g_gic, 29u);
    timer_start_tick(10000);        /* 100 Hz */
    console_printf("timer: tick 10 ms, load %u\n", (u32)TIMER_FREQ_HZ / 100u);

    /* Two delays that must differ by about their ratio, which is how the
     * timer frequency is checked without a reference clock. */
    {
        u64 a = timer_now_us();
        timer_delay_us(1000);
        u64 b = timer_now_us();
        timer_delay_us(10000);
        u64 c = timer_now_us();
        console_printf("timer: 1 ms took %u us, 10 ms took %u us\n",
                       (u32)(b - a), (u32)(c - b));
    }

    console_puts("PE bring-up done, ticking\n");

    /* The tablet resets after the time base is up, and nothing came back on
     * the serial port. Two suspects, and this loop tells them apart:
     *
     *   - an exception with no usable handler, which now prints a reason
     *     instead of silently resetting (the handlers are not weak any more);
     *   - the image itself being overwritten, which no handler can report.
     *
     * A reset with no FATAL line means the CPU left through a path that runs
     * no C at all -- a real reset, or a jump into garbage. A reset after a
     * FATAL line names the fault. */
    {
        u32 last = 0;
        u32 since = 0;
        u32 beats = 0;

        for (;;) {
            u32 now = (u32)timer_tick_count();

            /* A watchdog stops being fed the moment the CPU stops running, so
             * the counter must advance. If it does not, say so on the port
             * instead of spinning in silence: a frozen tick is a different
             * bug from a dead kernel. */
            since++;
            if (since > 2000000u) {
                console_printf("timer: FROZEN at tick=%u t=%u us\n",
                               now, (u32)timer_now_us());
                since = 0;
            }

            if (now != last) {
                last = now;
                since = 0;
                beats++;
                /* Dots first, then a line: the first few seconds of the log
                 * are what matters when the tablet resets. */
                if (beats <= 20u)
                    console_puts(".");
                if ((now % 100u) == 0) {
                    console_puts("\n");
                    console_printf("alive tick=%u t=%u us\n",
                                   now, (u32)timer_now_us());
                }
            }
        }
    }
}

/* libgcc's division-by-zero helper calls raise() on the arm-linux-gnueabi
 * toolchain (arm-none-eabi does not). There is no libc here: a division by
 * zero is a bug, so stop. */
int raise(int sig) { (void)sig; for (;;) ; }
