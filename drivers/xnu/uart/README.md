# PXA986 serial driver for XNU

Status: **written, tested on the host, never built against XNU, never run on
the tablet.**

## What it is

`pxa986_serial.c` holds two layers on purpose:

1. **Hardware layer** (`pxa_uart_hw_*`, `pxa986_rx_*`): plain C, no XNU types.
   It programs the 16550-style PXA UART and moves bytes between the FIFO and a
   ring buffer. It can be built and tested anywhere.
2. **XNU glue**: what the kernel needs to own the port — init/shutdown, the
   interrupt entry point, the console sink, and a polling fallback for early
   boot.

The XNU-specific calls are **hooks**, marked `HOOK(...)`, and are the only
places to touch once the kernel tree is available. They are left as hooks on
purpose: the exact `PE_*` / `IODispatchSource` signatures depend on the XNU
version, which is still blocked on the kernelcache decryption.

| Hook | What it needs from the tree |
|------|-----------------------------|
| `HOOK(port)` | the port and UART clock measured on the tablet |
| `HOOK(irq)` | the ICU source number of that port (T110: UART1 = 21/22, UART2 = 23/24, UART0 = 4/5) |
| `HOOK(IOService)` | `class PXA986Serial : public IOService`, `start()`/`stop()` |
| `HOOK(interrupt)` | interrupt allocation for ICU irq → `pxa986_serial_irq()` |
| `HOOK(console)` | registering `pxa986_serial_putc()` as the console sink |
| `HOOK(early)` | calling `pxa986_serial_init()` before the PE's console init |

## Host self-test

No cross compiler and no XNU are needed: the test replaces the two register
accessors with a fake UART and checks the parts a wrong guess would break.

    cc -DPXA986_SERIAL_HOST -I. pxa986_serial.c tests/pxa986_serial_test.c -o t && ./t

It covers: the divisor for 115200 @ 14.7456 MHz, one byte out, one byte in,
interrupt acknowledgement, FIFO → ring → consumer ordering, and ring overflow
(which must count overruns instead of corrupting data).

## Why this driver comes first

The kernel cannot report anything until a console works, and every later
driver (SDHCI, LCD, I2C, touch) will be debugged through this port. It is also
the cheapest driver to get right: the register layout is the same 16550 one the
platform expert already uses.

## Still to confirm on the tablet

- Which UART is on the debug pads, and its clock (the PE prints LSR for all
  three at boot).
- The ICU source and the cascade into GIC SPI 1.
- Whether the bootloader leaves the pin mux and the unit clock enabled.
