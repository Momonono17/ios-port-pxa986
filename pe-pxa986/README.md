# Platform expert (PXA986)

The platform expert is the part of XNU that knows the machine: it brings the
CPU up, routes interrupts, drives the clock and the console, and provides the
hooks XNU expects from a new platform. Nothing here comes from an Apple
platform: the PXA986 has no Apple peripherals, so everything is written from
the SoC side.

Status: **written, built on GitHub only, not run.** The image is compiled by
the `build` GitHub Actions workflow (ARM GNU toolchain on the runner), because
nothing is installed on the development machine. Nothing has been tried on the
tablet.

## Layout

| Path | Contents |
|------|----------|
| `boot/start.S` | entry point, 8-vector table, exception trampolines (and nothing else: see `boot/stacks.c`) |
| `boot/stacks.c` | one stack per ARM mode, `pe_context_switch`, `pe_usleep_loops` |
| `pe_main.c` | `pe_main()`: bring-up order, probes, weak exception handlers |
| `include/pxa986.h` | every address the PE uses, with its source |
| `include/cpu.h` | Cortex-A9 CP15 accessors (id, PERIPHBASE, CTR, CNTFRQ, IRQ mask) |
| `include/io.h` | the only way to touch registers (`io_read32_offset`, ...) |
| `include/console.h` | early console, `console_printf` (`%s %c %d %u %x %p`) |
| `include/uart.h` | PXA 16550-style UART |
| `include/a9mpcore.h` | SCU, private timer, global timer |
| `include/gic.h` | PL390 GIC |
| `include/icu.h` | Marvell interrupt controller (mux in front of the GIC) |
| `drivers/*.c` | the implementations |
| `pe.ld` | link script, image at `0x10008000` |

## Boot order and why

1. **Vectors first.** `VBAR` is set to `pe_vectors` before anything else can
   fault, so a bad address reports itself instead of resetting the tablet.
2. **Console before everything.** The UART is probed among UART1/UART2/UART0
   and written to *before* it is initialised (`console_early`), so the first
   lines appear even if the divisor is wrong for the real clock.
3. **CPU discovery.** `PERIPHBASE` (CP15 c15) gives the real address of the
   A9 private peripherals, so the GIC and timers are never at a guessed
   address. `CNTFRQ` gives the timer frequency.
4. **Timers.** The global timer is started first; every later wait is
   expressed in real time, not in guessed loop counts.
5. **GIC + ICU.** The GIC is programmed for the cascade line only; the
   Marvell ICU (96 sources) is fully masked and cleared, then the cascade is
   unmasked. Nothing in a peripheral is enabled before the console can report
   a spurious interrupt.
6. **Probes.** Every block the port needs (LCD, SDHCI, APMU, both timer banks,
   ICU, all three UARTs) is read and printed. A wrong address from
   `notes/registres-pxa986.md` shows up as a failed line, not a hang.

## Register bases used (all from the T110 kernel, none verified on device)

- APB: `0xd4000000`
- UART0 `0xd4036000`, UART1 `0xd4017000`, UART2 `0xd4018000`
- ICU `0xd4282000` (96 sources, 3 banks of cause/mask, write-1-to-clear)
- APMU `0xd4282800`
- Timers `0xd4014000` (timer0) and `0xd4016000` (timer1)
- LCD `0xd420b000`, DSI1 `0xd420b800`, DSI2 `0xd420ba00`
- SDHCI `0xd4280000`, `0xd4280800`, `0xd4281000`
- Cortex-A9: SCU/private timer/global timer/GIC all relative to `PERIPHBASE`
- ICU output is assumed to be **GIC SPI 1** (IRQ 33) — to be confirmed.

## Build

On GitHub: the `build` workflow (`.github/workflows/build.yml`) runs on every
push touching `pe-pxa986/` and uploads `pe.bin`, `pe.elf` and the build log as
artifacts of the run.

Locally, with an ARM GNU toolchain on `PATH`:

    make CROSS=arm-none-eabi-

produces `pe.bin`, a raw image to be loaded at `0x10008000`.

## Static checks

    python tools/check_pe.py

`tools/check_pe.py` performs the checks that would otherwise only show up as
a silent hang on the tablet: vector table shape and alignment, includes,
cross-file symbols, link address against `pxa986.h`, and stack symbols. It
currently reports 0 errors. The workflow runs it before the build, so a
structural mistake fails before the compiler is even called.

## What must be answered on hardware before going further

1. Which UART is on the debug pads, and its clock. Until then the console
   runs at a guessed 57600 baud on a 14.7456 MHz clock; both are printed at
   boot so one capture corrects them.
2. Which SDHCI controller is the eMMC and which is the SD slot.
3. The ICU cascade line number in the GIC.
4. How the image is loaded and started (U-Boot `bootm`/`go`, fastboot, or an
   `.img`), and whether the bootloader leaves the UART clock and pin mux on.

## Next steps

- Add a `dmesg`-style ring buffer so the boot log survives into the kernel.
- MMU: identity map of the first 1 GiB with device memory for `0xd4xxxxxx`,
  before any driver assumes cacheable behaviour.
- Then the drivers, in this order: `uart` (console for the kernel), `sdhci`
  (root device), `lcd`/`dsi` (framebuffer), `i2c`+`bt532` (touch), `gpio`.
