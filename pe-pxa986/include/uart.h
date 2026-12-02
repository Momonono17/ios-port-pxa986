/* PXA2xx/PXA98x UART, 16550-compatible register layout (pxa2xx-uart).
 * Only the registers the polled console needs are described here. */
#ifndef PXA986_UART_H
#define PXA986_UART_H

#include "types.h"
#include "io.h"

#define UART_RBR        0x00u   /* receive buffer / transmit holding (read/write) */
#define UART_IER        0x04u
#define UART_IIR        0x08u
#define UART_FCR        0x08u   /* write: FIFO control */
#define UART_LCR        0x0Cu
#define UART_MCR        0x10u
#define UART_LSR        0x14u
#define UART_MSR        0x18u
#define UART_SPR        0x1Cu
#define UART_DLL        0x00u   /* when LCR.DLAB = 1 */
#define UART_DLH        0x04u
#define UART_IER_UUE    0x40u   /* PXA-specific: unit enable */

#define LSR_DR          (1u << 0)
#define LSR_OE          (1u << 1)
#define LSR_THRE        (1u << 5)
#define LSR_TEMT        (1u << 6)

#define LCR_8N1         0x03u
#define LCR_DLAB        (1u << 7)
#define FCR_ENABLE      0x01u
#define FCR_CLEAR       0x06u

typedef struct {
    uintptr_t base;
    u32 baud;
    u32 clock;
    u32 divisor;
} pxa_uart_t;

/* Program the UART: 8N1, FIFOs on, DLAB divisor from uart_clock/16/baud.
 * Returns 0 on success, -1 if the UART does not answer (no THRE ever). */
int pxa_uart_init(pxa_uart_t *u, uintptr_t base, u32 baud, u32 uart_clock);
int pxa_uart_putc(pxa_uart_t *u, char c);
int pxa_uart_getc(pxa_uart_t *u);          /* -1 if nothing received */
int pxa_uart_probe(uintptr_t base);        /* 1 if the block looks like a UART */
u32 pxa_uart_last_divisor(void);           /* divisor of the last successful init */

#endif
