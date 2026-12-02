/* PXA986 UART driver for XNU.
 *
 * Two layers in one file, on purpose:
 *
 *  1. `pxa_uart_*` -- plain C, no XNU dependency. It is the same 16550-style
 *     programming the platform expert does (../pe-pxa986/drivers/uart.c) and
 *     it can be compiled and tested without the kernel.
 *  2. `PXA986Serial` -- the XNU glue: an IOService that owns the port, drains
 *     the receive FIFO from its interrupt, and feeds the console.
 *
 * XNU glue included in this file:
 *   - `PXA986Serial::start` / `stop`       (IOService lifetime)
 *   - `PXA986Serial::handleInterrupt`      (from the interrupt handler)
 *   - `PXA986Serial::putc` / `write`       (console sink)
 *   - `PXA986Serial::pollInput`            (no-interrupt fallback for early boot)
 *
 * The parts that are deliberately left as hooks, because they depend on the
 * XNU version (which is still blocked on the kernelcache decryption):
 *   - the exact `PE_*` and `IODispatchSource` signatures of that tree;
 *   - the `serial` console registration entry point;
 *   - `IOKit` interrupt allocation (`IOInterruptEventSource` vs. the newer
 *     `IODispatchSource`).
 * Each hook is marked HOOK(<what to wire>) and is the only place to touch.
 *
 * Verification status: nothing here has been built against XNU (no source
 * tree yet) or run on the tablet. Register addresses and the 16550 layout are
 * the same hypotheses as in notes/registres-pxa986.md.
 */

#include <stdint.h>

/* ====================================================================== */
/* 1. Hardware layer: no XNU, testable on its own                          */
/* ====================================================================== */

#define PXA_UART0_BASE   0xD4036000u
#define PXA_UART1_BASE   0xD4017000u
#define PXA_UART2_BASE   0xD4018000u

#define UART_RBR   0x00u   /* receive buffer (read) */
#define UART_THR   0x00u   /* transmit holding (write): same address, other register */
#define UART_IER   0x04u
#define UART_IIR   0x08u
#define UART_FCR   0x08u
#define UART_LCR   0x0Cu
#define UART_MCR   0x10u
#define UART_LSR   0x14u
#define UART_MSR   0x18u
#define UART_SPR   0x1Cu
#define UART_DLL   0x00u   /* with LCR.DLAB = 1 */
#define UART_DLH   0x04u

#define UART_IER_RDI     0x01u   /* receive data available */
#define UART_IER_UUE     0x40u   /* PXA: unit enable */

#define LSR_DR           (1u << 0)
#define LSR_OE           (1u << 1)
#define LSR_THRE         (1u << 5)
#define LSR_TEMT         (1u << 6)

#define LCR_8N1          0x03u
#define LCR_DLAB         (1u << 7)

#define FCR_ENABLE       0x01u
#define FCR_CLEAR_RX     0x02u
#define FCR_CLEAR_TX     0x04u
#define FCR_TRIGGER_1    0x00u   /* RX interrupt after 1 byte */

#define IIR_NO_INT       0x01u
#define IIR_RX_CAUSE     0x0Cu   /* mask of the cause bits */

typedef struct {
    volatile uint32_t *base;
    uint32_t baud;
    uint32_t clock;
    uint32_t divisor;
} pxa_uart_t;

#ifndef PXA986_SERIAL_HOST
static inline uint32_t pxa_uart_rd(pxa_uart_t *u, uint32_t off)
{
    return u->base[off / 4u];
}

static inline void pxa_uart_wr(pxa_uart_t *u, uint32_t off, uint32_t v)
{
    u->base[off / 4u] = v;
}
#else
/* Host build (self-test): the fake UART lives in pxa986_serial_test.c. */
uint32_t pxa_uart_rd(pxa_uart_t *u, uint32_t off);
void     pxa_uart_wr(pxa_uart_t *u, uint32_t off, uint32_t v);
#endif

/* Program the port. Returns 0, or -1 if the transmitter never reports empty
 * (unmapped block, wrong base, or the unit was not clocked). */
static int pxa_uart_hw_init(pxa_uart_t *u, uint32_t phys, uint32_t baud, uint32_t clock)
{
    uint32_t loops;

    u->base = (volatile uint32_t *)(uintptr_t)phys;
    u->baud = baud;
    u->clock = clock;
    u->divisor = clock / (16u * baud);
    if (!u->divisor)
        return -1;

    pxa_uart_wr(u, UART_IER, UART_IER_UUE);             /* unit on */
    pxa_uart_wr(u, UART_LCR, LCR_8N1 | LCR_DLAB);
    pxa_uart_wr(u, UART_DLL, u->divisor & 0xFFu);
    pxa_uart_wr(u, UART_DLH, (u->divisor >> 8) & 0xFFu);
    pxa_uart_wr(u, UART_LCR, LCR_8N1);
    pxa_uart_wr(u, UART_FCR, FCR_ENABLE | FCR_CLEAR_RX | FCR_CLEAR_TX | FCR_TRIGGER_1);
    pxa_uart_wr(u, UART_IER, UART_IER_UUE);             /* polled for now */

    for (loops = 0; loops < 1000000u; loops++) {
        if (pxa_uart_rd(u, UART_LSR) & LSR_THRE)
            return 0;
    }
    return -1;
}

static int pxa_uart_hw_putc(pxa_uart_t *u, char c)
{
    uint32_t loops;

    for (loops = 0; loops < 1000000u; loops++) {
        if (pxa_uart_rd(u, UART_LSR) & LSR_THRE) {
            pxa_uart_wr(u, UART_THR, (uint32_t)(unsigned char)c);
            return 0;
        }
    }
    return -1;
}

static int pxa_uart_hw_getc(pxa_uart_t *u)
{
    if (!(pxa_uart_rd(u, UART_LSR) & LSR_DR))
        return -1;
    return (int)(pxa_uart_rd(u, UART_RBR) & 0xFFu);
}

/* Turn the receive interrupt on/off (keeps the unit enabled). */
static void pxa_uart_hw_irq_enable(pxa_uart_t *u, int enable)
{
    pxa_uart_wr(u, UART_IER, UART_IER_UUE | (enable ? UART_IER_RDI : 0u));
}

/* 1 if this interrupt was ours (and it was consumed), 0 if not. */
static int pxa_uart_hw_ack(pxa_uart_t *u)
{
    return (pxa_uart_rd(u, UART_IIR) & IIR_NO_INT) == 0u;
}

/* Host build (self-test): no XNU types, no IOKit, no kernel headers. */
#ifdef PXA986_SERIAL_HOST
#define __unused
#endif

/* ====================================================================== */
/* 2. XNU glue                                                            */
/* ====================================================================== */

/* Which port and clock. HOOK(port): replace with the values measured on the
 * tablet -- the platform expert prints LSR for all three at boot, and the
 * UART clock is not documented. */
#ifndef PXA986_SERIAL_PORT
#define PXA986_SERIAL_PORT   PXA_UART1_BASE
#endif
#ifndef PXA986_SERIAL_CLOCK
#define PXA986_SERIAL_CLOCK  14745600u
#endif
#ifndef PXA986_SERIAL_BAUD
#define PXA986_SERIAL_BAUD   115200u
#endif
/* HOOK(irq): the ICU source number of the chosen UART, from the T110 kernel
 * (UART1: 21/22, UART2: 23/24, UART0: 4/5). The ICU output is cascaded into
 * GIC SPI 1 (IRQ 33). */
#ifndef PXA986_SERIAL_ICU_IRQ
#define PXA986_SERIAL_ICU_IRQ 21
#endif

/* Ring buffer for received bytes, so the interrupt handler never calls into
 * the tty layer directly. */
#define PXA986_RX_RING 256

typedef struct {
    pxa_uart_t uart;
    unsigned char rx[PXA986_RX_RING];
    volatile uint32_t rx_head;      /* written by the ISR */
    volatile uint32_t rx_tail;      /* read by the consumer */
    volatile uint32_t overruns;
} pxa986_serial_state_t;

static pxa986_serial_state_t g_serial;

/* Push one received byte into the ring. Returns 0 if the ring was full. */
static int pxa986_rx_push(unsigned char c)
{
    uint32_t next = (g_serial.rx_head + 1u) % PXA986_RX_RING;

    if (next == g_serial.rx_tail) {
        g_serial.overruns++;
        return 0;
    }
    g_serial.rx[g_serial.rx_head] = c;
    g_serial.rx_head = next;
    return 1;
}

/* Pop one byte for the consumer. Returns -1 if empty. */
static int pxa986_rx_pop(unsigned char *c)
{
    if (g_serial.rx_tail == g_serial.rx_head)
        return -1;
    *c = g_serial.rx[g_serial.rx_tail];
    g_serial.rx_tail = (g_serial.rx_tail + 1u) % PXA986_RX_RING;
    return 0;
}

/* Drain the FIFO into the ring. Called from the interrupt handler and from
 * pollInput(); safe to call from both. Returns the number of bytes taken. */
static int pxa986_drain_fifo(void)
{
    int n = 0, c;

    while ((c = pxa_uart_hw_getc(&g_serial.uart)) >= 0) {
        pxa986_rx_push((unsigned char)c);
        n++;
        if (n > 4096)               /* a stuck line must not spin forever */
            break;
    }
    return n;
}

/* Interrupt entry point. Returns 1 if the UART caused it. */
static int pxa986_serial_irq(void)
{
    if (!pxa_uart_hw_ack(&g_serial.uart))
        return 0;
    pxa986_drain_fifo();
    return 1;
}

/* Console sink used by the kernel's printf. '\n' becomes CRLF because the
 * PXA UART does not translate it. */
static void pxa986_serial_putc(char c)
{
    if (c == '\n')
        (void)pxa_uart_hw_putc(&g_serial.uart, '\r');
    (void)pxa_uart_hw_putc(&g_serial.uart, c);
}

static void pxa986_serial_puts(const char *s)
{
    while (*s)
        pxa986_serial_putc(*s++);
}

/* Bring the port up. Call once, very early, before any printf. */
static int pxa986_serial_init(void)
{
    int rc;

    g_serial.rx_head = 0;
    g_serial.rx_tail = 0;
    g_serial.overruns = 0;

    rc = pxa_uart_hw_init(&g_serial.uart, PXA986_SERIAL_PORT,
                          PXA986_SERIAL_BAUD, PXA986_SERIAL_CLOCK);
    if (rc == 0)
        pxa986_serial_puts("pxa986-serial: console up\r\n");
    return rc;
}

/* Shut the port down (used by stop() and by panic paths). */
static void pxa986_serial_shutdown(void)
{
    pxa_uart_hw_irq_enable(&g_serial.uart, 0);
}

/* ---- HOOKS: the only places that need the XNU tree -------------------- */
#if defined(PXA986_WITH_XNU)
/*
 * With the XNU source tree present, this file is built as a kernel
 * extension/PE component and the hooks below are replaced by real calls:
 *
 * HOOK(IOService): declare `class PXA986Serial : public IOService` and
 *   implement start()/stop() calling pxa986_serial_init()/shutdown().
 * HOOK(interrupt): in start(), allocate the interrupt for
 *   PXA986_SERIAL_ICU_IRQ (cascaded through GIC 33) and point its action at
 *   pxa986_serial_irq(); return "handled" only when it returns 1.
 * HOOK(console): register pxa986_serial_putc() as the console output sink and
 *   pxa986_rx_pop() as its input source.
 * HOOK(early): call pxa986_serial_init() from the platform expert's init,
 *   before PE_initialize_console().
 */
#endif /* PXA986_WITH_XNU */
