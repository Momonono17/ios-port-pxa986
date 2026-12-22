#include "console.h"
#include "uart.h"
#include "io.h"

static pxa_uart_t console_uart;
static int console_ready;
/* Early console: write straight to the UART before console_init(), so the
 * very first lines of a boot (and any failure in init) are still visible. */
static uintptr_t console_early_base;

void console_early(uintptr_t uart_base)
{
    console_early_base = uart_base;
}

void console_init(uintptr_t uart_base, u32 baud, u32 uart_clock)
{
    console_ready = (pxa_uart_init(&console_uart, uart_base, baud, uart_clock) == 0);
}

void console_putc(char c)
{
    if (!console_ready) {
        if (!console_early_base)
            return;
        if (!io_poll_set32(console_early_base, UART_LSR, LSR_THRE, 1000000u))
            return;
        if (c == '\n')
            io_write32_offset(console_early_base, UART_RBR, (u32)'\r');
        io_write32_offset(console_early_base, UART_RBR, (u32)(u8)c);
        return;
    }
    if (c == '\n')
        (void)pxa_uart_putc(&console_uart, '\r');
    (void)pxa_uart_putc(&console_uart, c);
}

void console_puts(const char *s)
{
    while (*s)
        console_putc(*s++);
}

void console_put_hex32(u32 v)
{
    static const char digits[] = "0123456789abcdef";
    int shift;

    console_puts("0x");
    for (shift = 28; shift >= 0; shift -= 4)
        console_putc(digits[(v >> shift) & 0xFu]);
}

void console_put_dec(u64 v)
{
    char buf[21];
    int i = 0;

    if (v == 0) {
        console_putc('0');
        return;
    }
    while (v && i < (int)sizeof(buf) - 1) {
        buf[i++] = (char)('0' + (int)(v % 10u));
        v /= 10u;
    }
    while (i--)
        console_putc(buf[i]);
}

/* Tiny formatter: %s %c %d %u %x %p %% -- no width or padding. */
void console_printf(const char *fmt, ...)
{
    __builtin_va_list ap;
    const char *s;

    __builtin_va_start(ap, fmt);
    for (s = fmt; *s; s++) {
        if (*s != '%') {
            console_putc(*s);
            continue;
        }
        s++;
        switch (*s) {
        case 's':
            console_puts(__builtin_va_arg(ap, const char *));
            break;
        case 'c':
            console_putc((char)__builtin_va_arg(ap, int));
            break;
        case 'd': {
            int v = __builtin_va_arg(ap, int);
            if (v < 0) {
                console_putc('-');
                console_put_dec((u64)(-(v + 1)) + 1u);
            } else {
                console_put_dec((u64)v);
            }
            break;
        }
        case 'u':
            console_put_dec((u64)__builtin_va_arg(ap, unsigned int));
            break;
        case 'x':
            console_put_hex32((u32)__builtin_va_arg(ap, unsigned int));
            break;
        case 'p':
            console_put_hex32((u32)(uintptr_t)__builtin_va_arg(ap, void *));
            break;
        case '%':
            console_putc('%');
            break;
        case 0:
            goto done;
        default:
            console_putc('%');
            console_putc(*s);
            break;
        }
    }
done:
    __builtin_va_end(ap);
}
