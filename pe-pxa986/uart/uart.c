#include "uart.h"

void uart_putc(char c)
{
    while (!(UART_LSR & LSR_THRE))
        ;
    UART_RBR_THR = (unsigned int)c;
}

void uart_puts(const char *s)
{
    while (*s) {
        if (*s == '\n')
            uart_putc('\r');
        uart_putc(*s++);
    }
}

void uart_main(void)
{
    uart_puts("hello from bare metal PXA986\n");
    for (;;)
        ;
}
