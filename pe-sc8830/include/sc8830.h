/* Spreadtrum SC8830 / SC7730S (SM-T113, "goyavewifi") address map for the PE.
 *
 * Sources:
 *   - Thunderoar/latest_goyave_kernel: arch/arm/mach-sc/include/mach/__hardware-sc8830.h
 *   - Thunderoar/latest_goyave_kernel: arch/arm/boot/dts/sprd-scx35_goyavewifi_rev04.dts
 *   - vizPilot/edk2-goyavewifi: SC8830Pkg/Devices/goyavewifi.dsc
 */
#ifndef SC8830_SC8830_H
#define SC8830_SC8830_H

#include "types.h"

/* --- CPU: Cortex-A7 MPCore ---------------------------------------------- */
#define CORTEX_A7_PERIPH_BASE     0x12000000u

#define CPU_PERIPHBASE_REG        0x00000004u
#define CPU_CTR_REG               0x00000000u

/* GIC-400 v2 */
#define GIC_DIST_BASE             0x12001000u
#define GIC_CPU_BASE              0x12002000u
#define GIC_DIST_CTRL             0x000u
#define GIC_DIST_TYPE             0x004u
#define GIC_DIST_ISENABLER        0x100u
#define GIC_DIST_IPRIORITY        0x400u
#define GIC_DIST_ITARGETS         0x800u
#define GIC_DIST_ICFG             0xC00u
#define GIC_CPU_CTRL              0x000u
#define GIC_CPU_PRIMASK           0x004u
#define GIC_CPU_IACK              0x00Cu
#define GIC_CPU_EOI               0x010u

/* ARM Generic Timer (26 MHz) */
#define SC8830_ARCH_TIMER_HZ      26000000u
#define SC8830_ARCH_TIMER_PPI     30u

/* --- Spreadtrum APB / AON / AHB peripherals ----------------------------- */
#define SPRD_UART0_BASE           0x70000000u
#define SPRD_UART1_BASE           0x70100000u
#define SPRD_UART2_BASE           0x70200000u
#define SPRD_UART3_BASE           0x70300000u

#define SPRD_I2C0_BASE            0x70500000u
#define SPRD_I2C1_BASE            0x70600000u
#define SPRD_I2C2_BASE            0x70700000u

#define SPRD_INTC_BASE            0x40200000u
#define SPRD_APTIMER0_BASE        0x40220000u
#define SPRD_SYSCNT_BASE          0x40230000u
#define SPRD_GPIO_BASE            0x40280000u
#define SPRD_WDT_BASE             0x40290000u
#define SPRD_PIN_BASE             0x402A0000u

#define SPRD_USB_BASE             0x20200000u
#define SPRD_SDIO0_BASE           0x20300000u  /* microSD */
#define SPRD_SDIO1_BASE           0x20400000u  /* SDIO / WiFi */
#define SPRD_EMMC_BASE            0x20600000u  /* eMMC */
#define SPRD_LCDC_BASE            0x20800000u  /* DISPC0 */
#define SPRD_DSI_BASE             0x21800000u

/* --- DRAM & Framebuffer ------------------------------------------------- */
#define SC8830_DRAM_BASE          0x80000000u
#define SC8830_DRAM_SIZE          0x40000000u  /* 1 GiB */
#define SC8830_DRAM_PE_LOAD       0x80008000u  /* matches boot.img load address */
#define SC8830_FB_BASE            0x9EEF4000u  /* 1024x600 bootloader framebuffer */

#endif
