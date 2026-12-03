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
  depends on. Written, statically checked, **compiled only on CI, not run**.
- **Static checker** (`../tools/check_pe.py`): the structural checks a
  compiler would not give (vector table shape, symbols, link address).
- **CI build** (`.github/workflows/build.yml`): compiles the PE with the ARM
  GNU toolchain on GitHub's runner and uploads `pe.bin`; nothing is installed
  on the development machine.

## Blockers

1. **Kernelcache decryption.** The iPhone 5c kernelcache is an Img3 with a
   KBAG section. The kernelcache is now open (notes/kernelcache-ouvert.md),
so the exact XNU build can be read; before that, without the keys it could not be identified,
   and the version-specific parts of the PE (the `PE_state` layout, the
   machine-dependent calls) cannot be matched to a real source tree.
2. **No Apple peripherals.** No DCP (so no display firmware to reuse), no
   Apple interrupt controller, no Apple storage. Every driver is new.
3. **No hardware access yet.** Nothing has been run on the tablet, so every
   address in the notes is still a source-reading hypothesis.

## What unblocks what

| Blocker | Unblocks | How |
|---------|----------|-----|
| CI build | `pe.bin` from the GitHub runner, then the first serial capture | the `build` workflow does it; nothing is installed locally |
| First serial capture | console baud/clock, which UART is on the pads, real `PERIPHBASE`, timer frequency | one capture of the boot log |
| ICU cascade line | any interrupt-driven driver | read the GIC SPI that fires when an ICU source is unmasked |
| Kernelcache keys | the exact XNU version and the PE's machine-dependent glue | needs a decrypted 5c kernelcache |

## Next three steps

1. Get a green `build` run (`.github/workflows/build.yml`) and fix what the
   compiler says, then download `pe.bin` from the run's artifacts.
2. Get one line out of the tablet's serial pads, then correct the console
   settings and confirm `PERIPHBASE` and `CNTFRQ` from the log.
3. Only then start the kernel-side UART driver, so XNU can print.
