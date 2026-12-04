/*
 * Platform expert for the Marvell PXA988 / PXA986 (board goyawifi).
 *
 * The platform expert is the one piece of XNU that knows a board: it owns the
 * console, the interrupt controller, the time base and the framebuffer, and it
 * hands those to the rest of the kernel through gPESocDispatch.
 *
 * This file follows pe_apq8060.c, which is the only other Cortex-A9 board in
 * darwin-on-arm/xnu, and replaces every Qualcomm register with its PXA988 one.
 * Where the Qualcomm version says "DUMMY" this one says "TODO" and says why:
 * a time base that returns zero boots the kernel into a hang, and pretending
 * otherwise would hide it.
 *
 * The UART is a 16550: the same programming as any PC serial port, which is why
 * putc/getc here are short.
 */

#if defined(BOARD_CONFIG_PXA988)

#include <mach/mach_types.h>

#include <IOKit/IOPlatformExpert.h>

#include <pexpert/pexpert.h>
#include <pexpert/arm/protos.h>
#include <pexpert/arm/boot.h>

#include <machine/machine_routines.h>

#include <vm/pmap.h>
#include <arm/pmap.h>

#include "pxa988.h"

#define KPRINTF_PREFIX  "PE_PXA988: "

#define HwReg(x) *((volatile unsigned long*)(x))

extern void rtclock_intr(arm_saved_state_t * regs);
extern void rtc_configure(uint64_t hz);

/* Mapped once in pxa988_uart_init() and used by the console from then on. */
vm_offset_t gPXA988UartBase;
vm_offset_t gPXA988GICDistBase;
vm_offset_t gPXA988GICCPUBase;
vm_offset_t gPXA988TimerBase;

static uint64_t clock_decrementer = 0;
static boolean_t clock_initialized = FALSE;
static boolean_t clock_had_irq = FALSE;
static uint64_t clock_absolute_time = 0;

/* 16550 registers, as offsets from the UART base. */
#define UART_RBR    0           /* receive buffer, read */
#define UART_THR    0           /* transmit hold, write */
#define UART_IER    1
#define UART_FCR    2
#define UART_LCR    3
#define UART_MCR    4
#define UART_LSR    5
#define UART_LSR_DR         0x01
#define UART_LSR_THRE       0x20
#define UART_LCR_DLAB       0x80
#define UART_LCR_8N1        0x03

static inline void uart_write(int reg, unsigned char value)
{
    *((volatile unsigned char *)(gPXA988UartBase + reg)) = value;
}

static inline unsigned char uart_read(int reg)
{
    return *((volatile unsigned char *)(gPXA988UartBase + reg));
}

void PXA988_putc(int c)
{
    if (!gPXA988UartBase)
        return;

    /* Wait for the transmit register to empty, with a bound: a console that
     * spins forever on a dead UART hides the panic it was going to print. */
    for (int spin = 0; spin < 100000; spin++) {
        if (uart_read(UART_LSR) & UART_LSR_THRE)
            break;
    }
    uart_write(UART_THR, (unsigned char)c);
}

int PXA988_getc(void)
{
    if (!gPXA988UartBase)
        return -1;
    if (!(uart_read(UART_LSR) & UART_LSR_DR))
        return -1;
    return (int)uart_read(UART_RBR);
}

void PXA988_uart_init(void)
{
    gPXA988UartBase = ml_io_map(PXA988_UART1_BASE, PAGE_SIZE);
    gPXA988GICDistBase = ml_io_map(PXA988_GIC_DIST_BASE, PAGE_SIZE);
    gPXA988GICCPUBase = ml_io_map(PXA988_GIC_CPU_BASE, PAGE_SIZE);
    gPXA988TimerBase = ml_io_map(PXA988_MPCORE_PERIPH, PAGE_SIZE);

    /* 8N1, FIFOs on. The baud rate is set by the bootloader; rewriting the
     * divisor needs the UART's clock, which this kernel does not know yet. */
    uart_write(UART_IER, 0x00);
    uart_write(UART_LCR, UART_LCR_8N1);
    uart_write(UART_FCR, 0x07);
}

/* --------------------------------------------------------------- interrupts */

static void pxa988_gic_dist_init(void)
{
    uint32_t i;
    uint32_t num_irq;
    uint32_t cpumask = 1;

    cpumask |= cpumask << 8;
    cpumask |= cpumask << 16;

    HwReg(gPXA988GICDistBase + GIC_DIST_CTRL) = 0;

    num_irq = HwReg(gPXA988GICDistBase + GIC_DIST_CTR) & 0x1f;
    num_irq = (num_irq + 1) * 32;

    /* Level-sensitive, active high: the PXA988's own interrupt lines are
     * level, unlike the Qualcomm board this file is modelled on. */
    for (i = 32; i < num_irq; i += 16)
        HwReg(gPXA988GICDistBase + GIC_DIST_CONFIG + i * 4 / 16) = 0;

    for (i = 32; i < num_irq; i += 4)
        HwReg(gPXA988GICDistBase + GIC_DIST_TARGET + i * 4 / 4) = cpumask;

    for (i = 0; i < num_irq; i += 4)
        HwReg(gPXA988GICDistBase + GIC_DIST_PRI) = 0xa0a0a0a0;

    for (i = 0; i < num_irq; i += 32)
        HwReg(gPXA988GICDistBase + GIC_DIST_ENABLE_CLEAR + i * 4 / 32) = 0xffffffff;

    HwReg(gPXA988GICDistBase + GIC_DIST_CTRL) = 0x1;
}

static void pxa988_gic_cpu_init(void)
{
    HwReg(gPXA988GICCPUBase + GIC_CPU_PRIMASK) = 0xf0;
    HwReg(gPXA988GICCPUBase + GIC_CPU_CTRL) = 0x1;
}

void PXA988_interrupt_init(void)
{
    assert(gPXA988GICDistBase && gPXA988GICCPUBase);

    pxa988_gic_dist_init();
    pxa988_gic_cpu_init();
}

/* ----------------------------------------------------------------- the clock */

uint64_t PXA988_timer_value(void);
void PXA988_timer_enabled(int enable);

static void timer_configure(void)
{
    /*
     * The Cortex-A9 private timer runs on the CPU clock divided by its prescaler.
     * The T110 runs its A9 at 1.2 GHz; with a prescaler of 1 the decrementer
     * counts at 600 MHz. Both numbers are from the T110's clock table, and both
     * are TODO: read them from the clock manager instead of assuming them.
     */
    uint64_t hz = 600000000;

    gPEClockFrequencyInfo.timebase_frequency_hz = hz;
    clock_decrementer = 1000;

    kprintf(KPRINTF_PREFIX "timebase %llu Hz\n", hz);

    rtc_configure(hz);
}

void PXA988_timebase_init(void)
{
    timer_configure();

    PXA988_timer_enabled(FALSE);

    uint32_t reg = GIC_DIST_ENABLE_SET + (PXA988_A9_IRQ / 32) * 4;
    uint32_t bit = 1 << (PXA988_A9_IRQ & 31);
    HwReg(gPXA988GICDistBase + reg) = bit;

    ml_set_interrupts_enabled(TRUE);

    PXA988_timer_enabled(TRUE);

    /* A time base that never ticks is a kernel that never schedules: wait for
     * the first interrupt rather than returning a clock that reads zero. */
    clock_initialized = TRUE;
    while (!clock_had_irq)
        barrier();
}

void PXA988_handle_interrupt(void *context)
{
    uint32_t irq_no = HwReg(gPXA988GICCPUBase + GIC_CPU_INTACK);

    if (irq_no == PXA988_A9_IRQ) {
        PXA988_timer_enabled(FALSE);
        clock_absolute_time += (clock_decrementer - (int64_t)PXA988_timer_value());
        rtclock_intr((arm_saved_state_t *)context);
        PXA988_timer_enabled(TRUE);
        clock_had_irq = TRUE;
    } else {
        irq_iokit_dispatch(irq_no);
    }

    HwReg(gPXA988GICCPUBase + GIC_CPU_EOI) = irq_no;
}

uint64_t PXA988_get_timebase(void)
{
    uint32_t timestamp;

    if (!clock_initialized)
        return 0;

    timestamp = (uint32_t)PXA988_timer_value();

    if (timestamp) {
        uint64_t v = clock_absolute_time;
        v += (uint64_t)(clock_decrementer - (uint64_t)timestamp);
        return v;
    } else {
        clock_absolute_time += clock_decrementer;
        return clock_absolute_time;
    }
}

uint64_t PXA988_timer_value(void)
{
    if (!gPXA988TimerBase)
        return 0;
    return (uint64_t)HwReg(gPXA988TimerBase + PXA988_A9_TIMER_COUNT);
}

void PXA988_timer_enabled(int enable)
{
    if (!gPXA988TimerBase)
        return;

    if (enable) {
        HwReg(gPXA988TimerBase + PXA988_A9_TIMER_LOAD) = (uint32_t)clock_decrementer;
        HwReg(gPXA988TimerBase + PXA988_A9_TIMER_CTRL) = 0x1;  /* enable, no IRQ */
        /* The private timer's interrupt is a PPI: enable it on the CPU side. */
        HwReg(gPXA988GICCPUBase + 0x10) = 0xffffffff;          /* GIC_CPU_PRIMASK */
    } else {
        HwReg(gPXA988TimerBase + PXA988_A9_TIMER_CTRL) = 0;
        barrier();
    }
}

/* ------------------------------------------------------------ the framebuffer */

void vcputc(__unused int l, __unused int u, int c);

void PXA988_framebuffer_init(void)
{
    char tempbuf[16];

    /* The bootloader hands over a running panel at this address, 600x1024 at
     * 32 bpp. TODO: read it from the boot arguments instead of fixing it. */
    PE_state.video.v_baseAddr = (unsigned long)PXA988_FB_BASE;
    PE_state.video.v_rowBytes = PXA988_PANEL_WIDTH * PXA988_PANEL_BPP;
    PE_state.video.v_width = PXA988_PANEL_WIDTH;
    PE_state.video.v_height = PXA988_PANEL_HEIGHT;
    PE_state.video.v_depth = 32;

    kprintf(KPRINTF_PREFIX "framebuffer %ux%u at 0x%lx\n", PXA988_PANEL_WIDTH,
            PXA988_PANEL_HEIGHT, (unsigned long)PXA988_FB_BASE);

    if (PE_parse_boot_argn("-early-fb-debug", tempbuf, sizeof(tempbuf)))
        initialize_screen((void *)&PE_state.video, kPEAcquireScreen);

    if (PE_parse_boot_argn("-graphics-mode", tempbuf, sizeof(tempbuf)))
        initialize_screen((void *)&PE_state.video, kPEGraphicsMode);
    else
        initialize_screen((void *)&PE_state.video, kPETextMode);
}

int PXA988_halt_restart(int type)
{
    return 0;
}

void PE_init_SocSupport_PXA988(void)
{
    gPESocDispatch.uart_getc = PXA988_getc;
    gPESocDispatch.uart_putc = PXA988_putc;
    gPESocDispatch.uart_init = PXA988_uart_init;

    gPESocDispatch.interrupt_init = PXA988_interrupt_init;
    gPESocDispatch.timebase_init = PXA988_timebase_init;
    gPESocDispatch.get_timebase = PXA988_get_timebase;
    gPESocDispatch.handle_interrupt = PXA988_handle_interrupt;

    gPESocDispatch.timer_value = PXA988_timer_value;
    gPESocDispatch.timer_enabled = PXA988_timer_enabled;

    gPESocDispatch.framebuffer_init = PXA988_framebuffer_init;

    PXA988_framebuffer_init();
    PXA988_uart_init();

    PE_halt_restart = PXA988_halt_restart;
}

void PE_init_SocSupport_stub(void)
{
    PE_early_puts("PE_init_SocSupport: Initializing for Marvell PXA988\n");
    PE_init_SocSupport_PXA988();
}

#endif /* BOARD_CONFIG_PXA988 */
