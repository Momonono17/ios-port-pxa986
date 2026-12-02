# iOS 9 port to Marvell PXA986 (skeleton)

Status: skeleton only. Nothing compiles and nothing boots yet.

## Layout
- `xnu-src/` : generic XNU source (to be downloaded; exact version still to be identified from the encrypted kernelcache)
- `pe-pxa986/` : platform expert to write (interrupts, timers, UART, base MMU setup)
- `drivers/` : drivers to write (display, touch, storage, WiFi, audio, power)
- `notes/` : SoC registers and documentation

## Known blockers
1. The iPhone 5c kernelcache is encrypted (Img3 with a KBAG section). Decryption keys are required to read it.
2. The iPhone 5c has no DCP (display coprocessor), so there is no display firmware to reuse.
3. The PXA986 has no Apple peripherals: the whole platform expert has to be written.

## Next step
Identify the exact XNU version, then download the matching generic source.
