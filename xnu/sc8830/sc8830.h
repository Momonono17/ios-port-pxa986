/*
 * Spreadtrum SC8830 / SC7730S (SM-T113, "goyavewifi"): addresses for the platform expert.
 *
 * Sources:
 *   - Thunderoar/latest_goyave_kernel: arch/arm/mach-sc/include/mach/__hardware-sc8830.h
 *   - Thunderoar/latest_goyave_kernel: arch/arm/boot/dts/sprd-scx35_goyavewifi_rev04.dts
 *   - vizPilot/edk2-goyavewifi: SC8830Pkg/Devices/goyavewifi.dsc, SC8830Pkg/SC8830Pkg.dsc
 */

#ifndef _SC8830_H_
#define _SC8830_H_

/* UART1: console (ttyS1, 115200n8) on SM-T113. */
#define SC8830_UART1_BASE       0x70100000

/* GIC-400 v2: distributor and CPU interface. */
#define SC8830_GIC_DIST_BASE    0x12001000
#define SC8830_GIC_CPU_BASE     0x12002000

/* System Counter (SYSCNT) and AP Timer 0. */
#define SC8830_SYSCNT_BASE      0x40230000
#define SC8830_APTIMER0_BASE    0x40220000
#define SC8830_ARCH_TIMER_HZ    26000000ULL

#define GIC_CPU_REG(off)        ((off))
#define GIC_DIST_REG(off)       ((off))

#define GIC_CPU_CTRL            GIC_CPU_REG(0x00)
#define GIC_CPU_PRIMASK         GIC_CPU_REG(0x04)
#define GIC_CPU_BINPOINT        GIC_CPU_REG(0x08)
#define GIC_CPU_INTACK          GIC_CPU_REG(0x0c)
#define GIC_CPU_EOI             GIC_CPU_REG(0x10)
#define GIC_CPU_RUNNINGPRI      GIC_CPU_REG(0x14)
#define GIC_CPU_HIGHPRI         GIC_CPU_REG(0x18)

#define GIC_DIST_CTRL           GIC_DIST_REG(0x000)
#define GIC_DIST_CTR            GIC_DIST_REG(0x004)
#define GIC_DIST_ENABLE_SET     GIC_DIST_REG(0x100)
#define GIC_DIST_ENABLE_CLEAR   GIC_DIST_REG(0x180)
#define GIC_DIST_PENDING_SET    GIC_DIST_REG(0x200)
#define GIC_DIST_PENDING_CLEAR  GIC_DIST_REG(0x280)
#define GIC_DIST_ACTIVE_BIT     GIC_DIST_REG(0x300)
#define GIC_DIST_PRI            GIC_DIST_REG(0x400)
#define GIC_DIST_TARGET         GIC_DIST_REG(0x800)
#define GIC_DIST_CONFIG         GIC_DIST_REG(0xc00)
#define GIC_DIST_SOFTINT        GIC_DIST_REG(0xf00)

/* ARM Generic Timer PPIs (GIC_PPI_START = 16): NS Phys = 30, Sec Phys = 29. */
#define GIC_PPI_START           16
#define GIC_SPI_START           32
#define INT_ARCH_TIMER_SEC      (GIC_PPI_START + 13) /* 29 */
#define INT_ARCH_TIMER_NS       (GIC_PPI_START + 14) /* 30 */
#define SC8830_TIMER_IRQ        INT_ARCH_TIMER_NS

/* Peripheral GIC IDs (SPI + 32). */
#define SC8830_INT_UART1        (GIC_SPI_START + 3)  /* 35 */
#define SC8830_INT_I2C1         (GIC_SPI_START + 12) /* 44 */
#define SC8830_INT_GPIO         (GIC_SPI_START + 35) /* 67 */
#define SC8830_INT_USB          (GIC_SPI_START + 55) /* 87 */
#define SC8830_INT_SDIO0        (GIC_SPI_START + 57) /* 89 */
#define SC8830_INT_EMMC         (GIC_SPI_START + 60) /* 92 */

/* Framebuffer: bootloader MIPI/LVDS panel at 0x9EEF4000, 1024x600. */
#define SC8830_FB_BASE          0x9EEF4000
#define SC8830_PANEL_WIDTH      1024
#define SC8830_PANEL_HEIGHT     600
#define SC8830_PANEL_BPP        4          /* 32 bpp */

#endif /* _SC8830_H_ */
