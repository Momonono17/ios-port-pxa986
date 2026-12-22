/* Spreadtrum SC8830 UART register layout (drivers/tty/serial/sprd_serial.c). */
#ifndef SC8830_UART_H
#define SC8830_UART_H

#include "types.h"
#include "io.h"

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
    uintptr_t base;
    u32 baud;
    u32 clock;
    u32 divisor;
} sprd_uart_t;

int sprd_uart_init(sprd_uart_t *u, uintptr_t base, u32 baud, u32 uart_clock);
int sprd_uart_putc(sprd_uart_t *u, char c);
int sprd_uart_getc(sprd_uart_t *u);
int sprd_uart_probe(uintptr_t base);
u32 sprd_uart_last_divisor(void);

/* Compatibility aliases for console.c */
typedef sprd_uart_t pxa_uart_t;
#define pxa_uart_init  sprd_uart_init
#define pxa_uart_putc  sprd_uart_putc
#define pxa_uart_getc  sprd_uart_getc
#define pxa_uart_probe sprd_uart_probe

#endif
