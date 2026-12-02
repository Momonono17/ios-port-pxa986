# iOS 9 port to Marvell PXA986 (skeleton)

Status: skeleton, plus a first version of the platform expert. Nothing boots yet:
the platform expert has never been compiled (no ARM toolchain on the development
machine) and never run on the tablet.

## Layout
- `xnu-src/` : generic XNU source (to be downloaded; exact version still to be identified from the encrypted kernelcache)
- `pe-pxa986/` : platform expert to write (interrupts, timers, UART, base MMU setup)
- `drivers/` : drivers to write (display, touch, storage, WiFi, audio, power)
- `notes/` : SoC registers and documentation

## Known blockers
1. The iPhone 5c kernelcache is encrypted (Img3 with a KBAG section). Decryption keys are required to read it.
2. The iPhone 5c has no DCP (display coprocessor), so there is no display firmware to reuse.
3. The PXA986 has no Apple peripherals: the whole platform expert has to be written.

## Platform expert

`pe-pxa986/` now holds a first version of the platform expert: entry point and
vector table, Cortex-A9 discovery (PERIPHBASE, timer frequency), SCU, global and
private timers, PL390 GIC, Marvell interrupt controller, polled console, and a
boot-time probe of every SoC block the port depends on. Read
[`pe-pxa986/README.md`](pe-pxa986/README.md) for the boot order and the
register bases, and [`notes/etat-du-port.md`](notes/etat-du-port.md) for the
blockers and the next three steps.

Static checks (no toolchain needed): `python tools/check_pe.py`.

## Next step
Build `pe.bin` with an ARM cross compiler, get one line out of the tablet's
serial pads, then identify the exact XNU version from a decrypted kernelcache.
