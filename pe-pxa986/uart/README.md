# UART bare-metal test (PXA986)

Writes a hello message to UART1 (0xD4017000) without any OS.

Build: `make CROSS=arm-linux-gnueabi-` (any ARM EABI cross compiler works). Load address 0x10008000, matching the U-Boot image from the T110.
Status: builds (uart.bin, 222 bytes). Not run on hardware. The boot.img packaging is not done yet.

Still to check on the tablet:
- UART1 clock and pin mux are enabled (the bootloader may not do it).
- Which UART is wired to the debug pads.
- Load address and how the image is started (the boot chain is not known yet).
