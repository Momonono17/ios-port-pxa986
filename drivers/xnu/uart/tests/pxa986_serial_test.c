/* Host self-test for the PXA986 serial driver's hardware layer.
 *
 * Builds and runs without XNU and without an ARM toolchain:
 *   cc -DPXA986_SERIAL_HOST -I.. pxa986_serial.c pxa986_serial_test.c -o test
 *
 * It replaces the two register accessors with a fake UART, then checks the
 * parts that a wrong guess would break on the tablet: the divisor, the
 * transmit path, the receive path, and the ring buffer's overflow behaviour.
 */
#include <stdio.h>
#include <string.h>

#define PXA986_SERIAL_HOST 1
#include "../pxa986_serial.c"

static uint32_t fake_regs[8];
static uint32_t last_write_off;     /* which register the last write went to */
static int thr_writes;              /* bytes written to the transmit register */
static char fake_tx[64];
static int fake_tx_n;
static const char *fake_rx = "ok\r\n";
static int fake_rx_n;
static int fake_rx_pos;
static uint32_t fake_iir = IIR_NO_INT;

uint32_t pxa_uart_rd(pxa_uart_t *u, uint32_t off)
{
    (void)u;
    if (off == UART_LSR) {
        uint32_t v = LSR_THRE | LSR_TEMT;

        if (fake_rx_pos < fake_rx_n)
            v |= LSR_DR;
        return v;
    }
    if (off == UART_IIR)
        return fake_iir;
    if (off == UART_RBR)
        return (uint32_t)(unsigned char)fake_rx[fake_rx_pos++];
    return fake_regs[off / 4u];
}

void pxa_uart_wr(pxa_uart_t *u, uint32_t off, uint32_t v)
{
    (void)u;
    last_write_off = off;
    /* Transmit holding register: 0x00 on this part, the same address as RBR
     * but a different register. Counting writes to RBR is what hid the bug
     * this test was written for. */
    if (off == UART_THR) {
        thr_writes++;
        if (fake_tx_n < (int)sizeof(fake_tx) - 1)
            fake_tx[fake_tx_n++] = (char)v;
    }
    fake_regs[off / 4u] = v;
}

static int failures;

static void expect(int cond, const char *what)
{
    printf("  %-54s %s\n", what, cond ? "ok" : "FAIL");
    if (!cond)
        failures++;
}

int main(void)
{
    pxa_uart_t u;
    unsigned char c;

    memset(fake_regs, 0, sizeof(fake_regs));
    fake_rx_n = (int)strlen(fake_rx);

    expect(pxa_uart_hw_init(&u, 0, 115200, 14745600u) == 0, "init on a ready UART");
    expect(u.divisor == 8u, "divisor 115200 @ 14.7456 MHz = 8");
    thr_writes = 0;
    expect(pxa_uart_hw_putc(&u, 'A') == 0, "putc succeeds");
    /* fake_tx_n also holds the init writes to the divisor latches, so count
     * the bytes that went to THR itself. */
    expect(thr_writes == 1, "putc wrote exactly one byte to THR");
    expect(fake_tx_n > 0 && fake_tx[fake_tx_n - 1] == 'A', "that byte was the character");
    expect(last_write_off == UART_THR, "the byte went to the transmit register");
    expect(pxa_uart_hw_getc(&u) == (int)'o', "getc reads the first input byte");
    expect(pxa_uart_hw_ack(&u) == 0, "ack says 'not ours' when IIR reports no interrupt");
    fake_iir = 0x04u;               /* receive data available */
    expect(pxa_uart_hw_ack(&u) == 1, "ack says 'ours' when IIR reports a cause");

    /* Receive path: FIFO -> ring -> consumer, in order. */
    g_serial.uart = u;
    g_serial.rx_head = g_serial.rx_tail = 0;
    fake_rx_pos = 1;                /* 'o' was consumed by the getc above */
    expect(pxa986_drain_fifo() == 3, "drain takes the 3 remaining bytes");
    expect(pxa986_rx_pop(&c) == 0 && c == 'k', "ring returns bytes in order (1/3)");
    expect(pxa986_rx_pop(&c) == 0 && c == '\r', "ring returns bytes in order (2/3)");
    expect(pxa986_rx_pop(&c) == 0 && c == '\n', "ring returns bytes in order (3/3)");
    expect(pxa986_rx_pop(&c) == -1, "ring empty after 3 pops");

    /* Overflow: the ring fills, the counter moves, nothing is corrupted. */
    g_serial.rx_head = g_serial.rx_tail = 0;
    g_serial.overruns = 0;
    {
        int i, pushed = 0;

        for (i = 0; i < PXA986_RX_RING * 2; i++)
            pushed += pxa986_rx_push((unsigned char)i);
        expect(pushed == PXA986_RX_RING - 1, "ring holds RING-1 bytes");
        expect(g_serial.overruns == PXA986_RX_RING + 1, "overruns counted");
    }

    printf("\n%s (%d failure%s)\n", failures ? "SELF-TEST FAILED" : "SELF-TEST OK",
           failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
