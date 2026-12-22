/* Minimal console: 16550-style PXA UART, polled. Used by the PE before any
 * interrupt or scheduler exists. */
#ifndef PXA986_CONSOLE_H
#define PXA986_CONSOLE_H

#include "types.h"

void console_early(uintptr_t uart_base);
void console_init(uintptr_t uart_base, u32 baud, u32 uart_clock);
void console_putc(char c);
void console_puts(const char *s);
void console_put_hex32(u32 v);
void console_put_dec(u64 v);
void console_printf(const char *fmt, ...);

#endif
