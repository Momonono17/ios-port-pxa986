# PXA986 APB timers

Register layer for the Marvell APB timer block (0xD4014000), taken from the
T110 kernel. Timer 2 (3.25 MHz) = udelay/time base, timer 1 (32 kHz) = slow
clocksource, timer 0 (32 kHz) = one-shot event, IRQ 45.

Host-tested, and checked on the tablet (2026-12-03): fast timer 3 250 000 ticks/s exactly, slow timer 32 785 ticks/s (0.05 % off 32768).

Useful as an independent clock: use it to measure the A9 private timer in the
PE and check its frequency assumption. The Cortex-A9 block (SCU/GIC/TWD) is at
0xD1DFE000 on this SoC (TWD +0x600), not 0xF8F00000 as in `pe-pxa986/include/pxa986.h`.
