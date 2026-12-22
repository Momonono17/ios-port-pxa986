#include "uart.h"
#include "cpu.h"

static u32 last_divisor;

int sprd_uart_probe(uintptr_t base)
{
    u32 sts1 = io_read32_offset(base, SPRD_UART_STS1);
    if (sts1 == 0xFFFFFFFFu)
        return 0;
    /* TX FIFO count must be <= 128 on a live Spreadtrum UART. */
    return SPRD_TX_FIFO_CNT(sts1) <= SPRD_TX_FIFO_MAX ? 1 : 0;
}

u32 sprd_uart_last_divisor(void)
{
    return last_divisor;
}

int sprd_uart_init(sprd_uart_t *u, uintptr_t base, u32 baud, u32 uart_clock)
{
    u32 div;
    u->base = base;
    u->baud = baud;
    u->clock = uart_clock;

    io_write32_offset(base, SPRD_UART_IEN, 0u);
    io_write32_offset(base, SPRD_UART_ICLR, 0xFFFFFFFFu);

    div = uart_clock / baud;
    if (div == 0)
        return -1;
    u->divisor = div;
    last_divisor = div;

    io_write32_offset(base, SPRD_UART_CLKD0, div & 0xFFFFu);
    io_write32_offset(base, SPRD_UART_CLKD1, (div >> 16) & 0x1Fu);
    /* 8N1: bit length = 3 (8 bits), no parity, 1 stop bit */
    io_write32_offset(base, SPRD_UART_CTL0, 0x1Cu);
    return 0;
}

int sprd_uart_putc(sprd_uart_t *u, char c)
{
    u32 loops;
    for (loops = 0; loops < 1000000u; loops++) {
        u32 sts1 = io_read32_offset(u->base, SPRD_UART_STS1);
        if (SPRD_TX_FIFO_CNT(sts1) < SPRD_TX_FIFO_MAX) {
            io_write32_offset(u->base, SPRD_UART_TXD, (u32)(u8)c);
            return 0;
        }
    }
    return -1;
}

int sprd_uart_getc(sprd_uart_t *u)
{
    u32 sts1 = io_read32_offset(u->base, SPRD_UART_STS1);
    if (SPRD_RX_FIFO_CNT(sts1) == 0u)
        return -1;
    return (int)(io_read32_offset(u->base, SPRD_UART_RXD) & 0xFFu);
}
