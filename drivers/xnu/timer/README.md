# PXA986 APB timers

Register layer for the Marvell APB timer block (0xD4014000), taken from the
T110 kernel. Timer 2 (3.25 MHz) = udelay/time base, timer 1 (32 kHz) = slow
clocksource, timer 0 (32 kHz) = one-shot event, IRQ 45.

Host-tested only. Not run on the tablet.

Useful as an independent clock: use it to measure the A9 private timer in the
PE and check its frequency assumption. The Cortex-A9 block (SCU/GIC/TWD) is at
0xD1DFE000 on this SoC (TWD +0x600), not 0xF8F00000 as in `pe-pxa986/include/pxa986.h`.
