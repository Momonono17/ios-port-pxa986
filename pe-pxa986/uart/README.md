# UART bare-metal test (PXA986)

Writes a hello message to UART1 (0xD4017000) without any OS.

Build: `make` (needs `arm-none-eabi-gcc`).
Status: NOT compiled or run yet. Not verified on hardware.

Still to check on the tablet:
- UART1 clock and pin mux are enabled (the bootloader may not do it).
- Which UART is wired to the debug pads.
- Load address and how the image is started (the boot chain is not known yet).
