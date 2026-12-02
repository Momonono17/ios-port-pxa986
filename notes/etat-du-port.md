# Notes: state of the PXA986 port

Working notes for the iOS 9 / XNU port to the Marvell PXA986 (Galaxy Tab 3
Lite 7.0, T110). Register work lives in `registres-pxa986.md`; this file
tracks what is done and what blocks what.

## Done

- **Address map collected** from the T110 kernel sources (APB, UART, I2C,
  ICU, APMU, timers, LCD, DSI, SDHCI). See `registres-pxa986.md`.
- **Bare-metal UART test** (`../pe-pxa986/uart/`): builds, 222 bytes, not run.
- **Platform expert, first version** (`../pe-pxa986/`): vectors, Cortex-A9
  discovery through `PERIPHBASE`, SCU, global and private timers, PL390 GIC,
  Marvell ICU, polled console, and a boot-time probe of every block the port
  depends on. Written, statically checked, **not built and not run**.
- **Static checker** (`../tools/check_pe.py`): no ARM toolchain on this
  machine, so the checks that a compiler would give are done here instead.

## Blockers

1. **Kernelcache decryption.** The iPhone 5c kernelcache is an Img3 with a
   KBAG section. Without the keys the exact XNU build cannot be identified,
   and the version-specific parts of the PE (the `PE_state` layout, the
   machine-dependent calls) cannot be matched to a real source tree.
2. **No Apple peripherals.** No DCP (so no display firmware to reuse), no
   Apple interrupt controller, no Apple storage. Every driver is new.
3. **No ARM cross compiler on the development machine.** `make` in
   `pe-pxa986/` has never run; the code has only been reviewed and checked
   statically.
4. **No hardware access yet.** Nothing has been run on the tablet, so every
   address in the notes is still a source-reading hypothesis.

## What unblocks what

| Blocker | Unblocks | How |
|---------|----------|-----|
| Cross compiler | building `pe.bin`, then the first serial capture | install `arm-none-eabi-gcc` (ARM GNU toolchain) and run `make` |
| First serial capture | console baud/clock, which UART is on the pads, real `PERIPHBASE`, timer frequency | one capture of the boot log |
| ICU cascade line | any interrupt-driven driver | read the GIC SPI that fires when an ICU source is unmasked |
| Kernelcache keys | the exact XNU version and the PE's machine-dependent glue | needs a decrypted 5c kernelcache |

## Next three steps

1. Build `pe.bin` with an ARM toolchain and fix what the compiler says.
2. Get one line out of the tablet's serial pads, then correct the console
   settings and confirm `PERIPHBASE` and `CNTFRQ` from the log.
3. Only then start the kernel-side UART driver, so XNU can print.
