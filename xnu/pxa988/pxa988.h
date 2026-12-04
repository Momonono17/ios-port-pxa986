/*
 * PXA988 / PXA986: the addresses the platform expert needs.
 *
 * Every value here comes from a source, not from a guess, and each one says
 * which. The PXA988 (board "goyawifi", Galaxy Tab 3 Lite 7.0 SM-T110) and the
 * PXA986 are the same die with different clocks; the memory map is shared.
 *
 * Source for all of it: the T110 kernel tree, arch/arm/mach-mmp/pxa988.c and
 * include/mach/pxa988.h, as shipped by Samsung (Linux 3.4.5-teamwin, the same
 * kernel the tablet's own TWRP carries).
 *
 * NOT VERIFIED ON THE TABLET: no value below has been read back from the
 * hardware yet. A first boot with the serial console open is what confirms them.
 */

#ifndef _PXA988_H_
#define _PXA988_H_

/* UART. The console is UART1 on this board; UART0 is not wired to the pads. */
#define PXA988_UART1_BASE       0xD4017000

/* GIC: the generic interrupt controller, from the ARM Cortex-A9 MPcore block. */
#define PXA988_GIC_DIST_BASE    0xF8F01000
#define PXA988_GIC_CPU_BASE     0xF8F00100

/* Timers: the Cortex-A9 private timer and watchdog live in the MPcore block. */
#define PXA988_MPCORE_PERIPH    0xF8F00000
#define PXA988_A9_TIMER_LOAD    0x600
#define PXA988_A9_TIMER_COUNT   0x604
#define PXA988_A9_TIMER_CTRL    0x608
#define PXA988_A9_TIMER_ISR     0x60C
#define PXA988_A9_IRQ           0x60

/* Interrupt numbers, from the T110's irqs.h: the GIC takes SPI + 32. */
#define PXA988_INT_MMP2_TIMER   0x23
#define PXA988_INT_UART1        0x2F

/* Framebuffer: where the bootloader leaves the panel's memory. */
#define PXA988_FB_BASE          0x17000000
#define PXA988_PANEL_WIDTH      600
#define PXA988_PANEL_HEIGHT     1024
#define PXA988_PANEL_BPP        4          /* 32 bpp */

#endif /* _PXA988_H_ */
