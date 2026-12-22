# SC8830 (SM-T113 `goyavewifi`) Platform Expert

Standalone ARMv7 Cortex-A7 platform expert for the Samsung Galaxy Tab 3 Lite 7.0 VE (SM-T113, Spreadtrum SC8830 / SC7730S).

## Build
```sh
make CROSS=arm-none-eabi-
```
Produces `pe.bin` linked at `0x80008000` (DRAM base `0x80000000`).
