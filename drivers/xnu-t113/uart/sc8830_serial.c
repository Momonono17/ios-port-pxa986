/* Spreadtrum SC8830 UART driver for XNU (SM-T113 goyavewifi).
 *
 * Register layout matches drivers/tty/serial/sprd_serial.c.
 * UART1 (0x70100000) is the console (ttyS1, 115200n8).
 */

#include <stdint.h>

#define SC8830_UART0_BASE   0x70000000u
#define SC8830_UART1_BASE   0x70100000u
#define SC8830_UART2_BASE   0x70200000u
#define SC8830_UART3_BASE   0x70300000u

#define SPRD_UART_TXD       0x00u
#define SPRD_UART_RXD       0x04u
#define SPRD_UART_STS0      0x08u
#define SPRD_UART_STS1      0x0Cu
#define SPRD_UART_IEN       0x10u
#define SPRD_UART_ICLR      0x14u
#define SPRD_UART_CTL0      0x18u
#define SPRD_UART_CTL1      0x1Cu
#define SPRD_UART_CTL2      0x20u
#define SPRD_UART_CLKD0     0x24u
#define SPRD_UART_CLKD1     0x28u
#define SPRD_UART_STS2      0x2Cu

#define SPRD_TX_FIFO_CNT(s) (((s) >> 8) & 0xFFu)
#define SPRD_RX_FIFO_CNT(s) ((s) & 0xFFu)
#define SPRD_TX_FIFO_MAX    128u

typedef struct {
    volatile uint32_t *base;
    uint32_t baud;
    uint32_t clock;
} sc8830_uart_t;

static inline void reg_write(sc8830_uart_t *u, uint32_t off, uint32_t val)
{
    u->base[off >> 2] = val;
}

static inline uint32_t reg_read(sc8830_uart_t *u, uint32_t off)
{
    return u->base[off >> 2];
}

int sc8830_uart_init(sc8830_uart_t *u, uintptr_t base, uint32_t baud, uint32_t clk_hz)
{
    uint32_t div;
    if (!base || !baud)
        return -1;
    u->base = (volatile uint32_t *)base;
    u->baud = baud;
    u->clock = clk_hz;

    reg_write(u, SPRD_UART_IEN, 0u);
    reg_write(u, SPRD_UART_ICLR, 0xFFFFFFFFu);

    div = clk_hz / baud;
    if (div == 0)
        return -1;
    reg_write(u, SPRD_UART_CLKD0, div & 0xFFFFu);
    reg_write(u, SPRD_UART_CLKD1, (div >> 16) & 0x1Fu);
    reg_write(u, SPRD_UART_CTL0, 0x1Cu); /* 8N1 */
    return 0;
}

int sc8830_uart_putc(sc8830_uart_t *u, char c)
{
    uint32_t spin;
    for (spin = 0; spin < 1000000u; spin++) {
        if (SPRD_TX_FIFO_CNT(reg_read(u, SPRD_UART_STS1)) < SPRD_TX_FIFO_MAX) {
            reg_write(u, SPRD_UART_TXD, (uint32_t)(uint8_t)c);
            return 0;
        }
    }
    return -1;
}

int sc8830_uart_getc(sc8830_uart_t *u)
{
    if (SPRD_RX_FIFO_CNT(reg_read(u, SPRD_UART_STS1)) == 0u)
        return -1;
    return (int)(reg_read(u, SPRD_UART_RXD) & 0xFFu);
}
