/*
 * Platform expert for the Spreadtrum SC8830 / SC7730S (SM-T113, goyavewifi).
 *
 * Owns the Spreadtrum UART1 console, GIC-400 interrupt controller, Cortex-A7
 * ARM Generic Timer timebase (26 MHz), and framebuffer handoff.
 */

#if defined(BOARD_CONFIG_SC8830)

#include <mach/mach_types.h>

#include <IOKit/IOPlatformExpert.h>

#include <pexpert/pexpert.h>
#include <pexpert/arm/protos.h>
#include <pexpert/arm/boot.h>

#include <machine/machine_routines.h>
#include <arm/machine_routines.h>

#include <vm/pmap.h>
#include <vm/vm_page.h>
#include <arm/pmap.h>

#include "sc8830.h"

#define KPRINTF_PREFIX  "PE_SC8830: "

#define HwReg(x) *((volatile unsigned long *)(x))

extern void rtclock_intr(arm_saved_state_t *regs);
extern void rtc_configure(uint64_t hz);

vm_offset_t gSC8830UartBase;
vm_offset_t gSC8830GICDistBase;
vm_offset_t gSC8830GICCPUBase;

static uint64_t clock_decrementer = 0;
static boolean_t clock_initialized = FALSE;
static boolean_t clock_had_irq = FALSE;
static uint64_t clock_absolute_time = 0;

/* Spreadtrum UART register offsets (drivers/tty/serial/sprd_serial.c). */
#define SPRD_UART_TXD       0x00
#define SPRD_UART_RXD       0x04
#define SPRD_UART_STS1      0x0C
#define SPRD_UART_IEN       0x10
#define SPRD_UART_ICLR      0x14

#define SPRD_TX_FIFO_CNT(s) (((s) >> 8) & 0xFF)
#define SPRD_RX_FIFO_CNT(s) ((s) & 0xFF)
#define SPRD_TX_FIFO_MAX    128

static inline void uart_write32(uint32_t reg, uint32_t value)
{
    *((volatile uint32_t *)(gSC8830UartBase + reg)) = value;
}

static inline uint32_t uart_read32(uint32_t reg)
{
    return *((volatile uint32_t *)(gSC8830UartBase + reg));
}

void SC8830_putc(int c)
{
    if (!gSC8830UartBase)
        return;

    for (int spin = 0; spin < 100000; spin++) {
        if (SPRD_TX_FIFO_CNT(uart_read32(SPRD_UART_STS1)) < SPRD_TX_FIFO_MAX)
            break;
    }
    uart_write32(SPRD_UART_TXD, (uint32_t)(c & 0xFF));
}

int SC8830_getc(void)
{
    if (!gSC8830UartBase)
        return -1;
    if (SPRD_RX_FIFO_CNT(uart_read32(SPRD_UART_STS1)) == 0)
        return -1;
    return (int)(uart_read32(SPRD_UART_RXD) & 0xFF);
}

void SC8830_uart_init(void)
{
    gSC8830UartBase = ml_io_map(SC8830_UART1_BASE, PAGE_SIZE);
    gSC8830GICDistBase = ml_io_map(SC8830_GIC_DIST_BASE, PAGE_SIZE);
    gSC8830GICCPUBase = ml_io_map(SC8830_GIC_CPU_BASE, PAGE_SIZE);

    /* Mask UART interrupts; baud rate is already configured by U-Boot/S-Boot. */
    uart_write32(SPRD_UART_IEN, 0x0);
    uart_write32(SPRD_UART_ICLR, 0xFFFFFFFF);
}

/* --------------------------------------------------------------- interrupts */

static void sc8830_gic_dist_init(void)
{
    uint32_t i;
    uint32_t num_irq;
    uint32_t cpumask = 1;

    cpumask |= cpumask << 8;
    cpumask |= cpumask << 16;

    HwReg(gSC8830GICDistBase + GIC_DIST_CTRL) = 0;

    num_irq = HwReg(gSC8830GICDistBase + GIC_DIST_CTR) & 0x1f;
    num_irq = (num_irq + 1) * 32;

    for (i = 32; i < num_irq; i += 16)
        HwReg(gSC8830GICDistBase + GIC_DIST_CONFIG + i * 4 / 16) = 0;

    for (i = 32; i < num_irq; i += 4)
        HwReg(gSC8830GICDistBase + GIC_DIST_TARGET + i * 4 / 4) = cpumask;

    for (i = 0; i < num_irq; i += 4)
        HwReg(gSC8830GICDistBase + GIC_DIST_PRI + i) = 0xa0a0a0a0;

    for (i = 0; i < num_irq; i += 32)
        HwReg(gSC8830GICDistBase + GIC_DIST_ENABLE_CLEAR + i * 4 / 32) = 0xffffffff;

    HwReg(gSC8830GICDistBase + GIC_DIST_CTRL) = 0x1;
}

static void sc8830_gic_cpu_init(void)
{
    HwReg(gSC8830GICCPUBase + GIC_CPU_PRIMASK) = 0xf0;
    HwReg(gSC8830GICCPUBase + GIC_CPU_CTRL) = 0x1;
}

void SC8830_interrupt_init(void)
{
    assert(gSC8830GICDistBase && gSC8830GICCPUBase);

    sc8830_gic_dist_init();
    sc8830_gic_cpu_init();
}

/* ----------------------------------------------------------------- the clock */

static inline uint32_t arch_timer_get_tval(void)
{
    uint32_t v;
    __asm__ volatile("mrc p15, 0, %0, c14, c2, 0" : "=r"(v));
    return v;
}

static inline void arch_timer_set_tval(uint32_t v)
{
    __asm__ volatile("mcr p15, 0, %0, c14, c2, 0" :: "r"(v));
}

static inline void arch_timer_set_ctl(uint32_t v)
{
    __asm__ volatile("mcr p15, 0, %0, c14, c2, 1" :: "r"(v));
}

uint64_t SC8830_timer_value(void);
void SC8830_timer_enabled(int enable);

static void timer_configure(void)
{
    uint64_t hz = SC8830_ARCH_TIMER_HZ;

    gPEClockFrequencyInfo.timebase_frequency_hz = hz;
    clock_decrementer = 26000; /* 1 ms at 26 MHz */

    kprintf(KPRINTF_PREFIX "timebase %llu Hz\n", hz);

    rtc_configure(hz);
}

void SC8830_timebase_init(void)
{
    timer_configure();

    SC8830_timer_enabled(FALSE);

    uint32_t reg = GIC_DIST_ENABLE_SET + (SC8830_TIMER_IRQ / 32) * 4;
    uint32_t bit = 1 << (SC8830_TIMER_IRQ & 31);
    HwReg(gSC8830GICDistBase + reg) = bit;

    ml_set_interrupts_enabled(TRUE);

    SC8830_timer_enabled(TRUE);

    clock_initialized = TRUE;
    while (!clock_had_irq)
        barrier();
}

void SC8830_handle_interrupt(void *context)
{
    uint32_t irq_no = HwReg(gSC8830GICCPUBase + GIC_CPU_INTACK);

    if (irq_no == SC8830_TIMER_IRQ) {
        SC8830_timer_enabled(FALSE);
        clock_absolute_time += (clock_decrementer - (int64_t)SC8830_timer_value());
        rtclock_intr((arm_saved_state_t *)context);
        SC8830_timer_enabled(TRUE);
        clock_had_irq = TRUE;
    } else {
        irq_iokit_dispatch(irq_no);
    }

    HwReg(gSC8830GICCPUBase + GIC_CPU_EOI) = irq_no;
}

uint64_t SC8830_get_timebase(void)
{
    uint32_t timestamp;

    if (!clock_initialized)
        return 0;

    timestamp = (uint32_t)SC8830_timer_value();

    if (timestamp) {
        uint64_t v = clock_absolute_time;
        v += (uint64_t)(clock_decrementer - (uint64_t)timestamp);
        return v;
    } else {
        clock_absolute_time += clock_decrementer;
        return clock_absolute_time;
    }
}

uint64_t SC8830_timer_value(void)
{
    return (uint64_t)arch_timer_get_tval();
}

void SC8830_timer_enabled(int enable)
{
    if (enable) {
        arch_timer_set_tval((uint32_t)clock_decrementer);
        arch_timer_set_ctl(0x1); /* ENABLE=1, IMASK=0 */
    } else {
        arch_timer_set_ctl(0x2); /* ENABLE=0, IMASK=1 */
        barrier();
    }
}

/* ------------------------------------------------------------ the framebuffer */

void vcputc(__unused int l, __unused int u, int c);

void SC8830_framebuffer_init(void)
{
    char tempbuf[16];

    PE_state.video.v_baseAddr = (unsigned long)SC8830_FB_BASE;
    PE_state.video.v_rowBytes = SC8830_PANEL_WIDTH * SC8830_PANEL_BPP;
    PE_state.video.v_width = SC8830_PANEL_WIDTH;
    PE_state.video.v_height = SC8830_PANEL_HEIGHT;
    PE_state.video.v_depth = 32;

    kprintf(KPRINTF_PREFIX "framebuffer %ux%u at 0x%lx\n", SC8830_PANEL_WIDTH,
            SC8830_PANEL_HEIGHT, (unsigned long)SC8830_FB_BASE);

    if (PE_parse_boot_argn("-early-fb-debug", tempbuf, sizeof(tempbuf)))
        initialize_screen((void *)&PE_state.video, kPEAcquireScreen);

    if (PE_parse_boot_argn("-graphics-mode", tempbuf, sizeof(tempbuf)))
        initialize_screen((void *)&PE_state.video, kPEGraphicsMode);
    else
        initialize_screen((void *)&PE_state.video, kPETextMode);
}

int SC8830_halt_restart(int type)
{
    return 0;
}

void PE_init_SocSupport_SC8830(void)
{
    gPESocDispatch.uart_getc = SC8830_getc;
    gPESocDispatch.uart_putc = SC8830_putc;
    gPESocDispatch.uart_init = SC8830_uart_init;

    gPESocDispatch.interrupt_init = SC8830_interrupt_init;
    gPESocDispatch.timebase_init = SC8830_timebase_init;
    gPESocDispatch.get_timebase = SC8830_get_timebase;
    gPESocDispatch.handle_interrupt = SC8830_handle_interrupt;

    gPESocDispatch.timer_value = SC8830_timer_value;
    gPESocDispatch.timer_enabled = SC8830_timer_enabled;

    gPESocDispatch.framebuffer_init = SC8830_framebuffer_init;

    SC8830_framebuffer_init();
    SC8830_uart_init();

    PE_halt_restart = SC8830_halt_restart;
}

void PE_init_SocSupport_stub(void)
{
    PE_early_puts("PE_init_SocSupport: Initializing for Spreadtrum SC8830\n");
    PE_init_SocSupport_SC8830();
}

#endif /* BOARD_CONFIG_SC8830 */
