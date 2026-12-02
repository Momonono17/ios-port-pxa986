#include "uart.h"
#include "cpu.h"

int pxa_uart_probe(uintptr_t base)
{
    u32 lsr;

    /* A UART with the transmitter enabled reports TEMT/THRE. Reading an
     * unmapped or non-UART block usually gives 0 or all-ones. */
    lsr = io_read32_offset(base, UART_LSR);
    if (lsr == 0x00000000u || lsr == 0xFFFFFFFFu)
        return 0;
    return (lsr & LSR_TEMT) ? 1 : 0;
}

static u32 last_divisor;

u32 pxa_uart_last_divisor(void)
{
    return last_divisor;
}

int pxa_uart_init(pxa_uart_t *u, uintptr_t base, u32 baud, u32 uart_clock)
{
    u32 loops;

    u->base = base;
    u->baud = baud;
    u->clock = uart_clock;

    /* PXA: enable the unit before touching the divisor. */
    io_write32_offset(base, UART_IER, UART_IER_UUE);

    u->divisor = uart_clock / (16u * baud);
    if (u->divisor == 0)
        return -1;
    last_divisor = u->divisor;

    io_write32_offset(base, UART_LCR, LCR_8N1 | LCR_DLAB);
    io_write32_offset(base, UART_DLL, u->divisor & 0xFFu);
    io_write32_offset(base, UART_DLH, (u->divisor >> 8) & 0xFFu);
    io_write32_offset(base, UART_LCR, LCR_8N1);

    io_write32_offset(base, UART_FCR, FCR_ENABLE | FCR_CLEAR);
    io_write32_offset(base, UART_IER, UART_IER_UUE);   /* polled: no IRQ */

    for (loops = 0; loops < 100000u; loops++) {
        if (io_read32_offset(base, UART_LSR) & LSR_THRE)
            return 0;
    }
    return -1;
}

int pxa_uart_putc(pxa_uart_t *u, char c)
{
    if (!io_poll_set32(u->base, UART_LSR, LSR_THRE, 1000000u))
        return -1;
    io_write32_offset(u->base, UART_RBR, (u32)(u8)c);
    return 0;
}

int pxa_uart_getc(pxa_uart_t *u)
{
    if (!(io_read32_offset(u->base, UART_LSR) & LSR_DR))
        return -1;
    return (int)(io_read32_offset(u->base, UART_RBR) & 0xFFu);
}
