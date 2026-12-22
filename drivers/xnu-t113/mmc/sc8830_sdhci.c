/* Spreadtrum SC8830 SDHCI/eMMC driver for XNU (SM-T113 goyavewifi).
 *
 * Register bases from arch/arm/mach-sc/include/mach/__hardware-sc8830.h:
 *   SDIO0 (microSD): 0x20300000 (SPI 57, GIC 89)
 *   SDIO1 (SDIO):    0x20400000
 *   EMMC  (SDIO3):   0x20600000 (SPI 60, GIC 92)
 */

#include <stdint.h>
#include <stddef.h>

#define SC8830_SDIO0_BASE        0x20300000u
#define SC8830_SDIO1_BASE        0x20400000u
#define SC8830_EMMC_BASE         0x20600000u

#define SDHCI_DMA_ADDRESS        0x00u
#define SDHCI_BLOCK_SIZE         0x04u
#define SDHCI_BLOCK_COUNT        0x06u
#define SDHCI_ARGUMENT           0x08u
#define SDHCI_TRANSFER_MODE      0x0Cu
#define SDHCI_COMMAND            0x0Eu
#define SDHCI_RESPONSE           0x10u
#define SDHCI_BUFFER             0x20u
#define SDHCI_PRESENT_STATE      0x24u
#define SDHCI_HOST_CONTROL       0x28u
#define SDHCI_POWER_CONTROL      0x29u
#define SDHCI_CLOCK_CONTROL      0x2Cu
#define SDHCI_TIMEOUT_CONTROL    0x2Eu
#define SDHCI_SOFTWARE_RESET     0x2Fu
#define SDHCI_NORMAL_INT_STATUS  0x30u
#define SDHCI_ERROR_INT_STATUS   0x32u
#define SDHCI_NORMAL_INT_ENABLE  0x34u
#define SDHCI_ERROR_INT_ENABLE   0x36u
#define SDHCI_CAPABILITIES       0x40u
#define SDHCI_HOST_VERSION       0xFEu

typedef struct {
    uintptr_t base;
    uint32_t caps;
    uint16_t version;
} sc8830_sdhci_t;

static inline uint32_t sdhci_read32(uintptr_t base, uint32_t off)
{
    return *(volatile uint32_t *)(base + off);
}

static inline void sdhci_write32(uintptr_t base, uint32_t off, uint32_t val)
{
    *(volatile uint32_t *)(base + off) = val;
}

static inline uint16_t sdhci_read16(uintptr_t base, uint32_t off)
{
    return *(volatile uint16_t *)(base + off);
}

static inline void sdhci_write8(uintptr_t base, uint32_t off, uint8_t val)
{
    *(volatile uint8_t *)(base + off) = val;
}

static inline uint8_t sdhci_read8(uintptr_t base, uint32_t off)
{
    return *(volatile uint8_t *)(base + off);
}

int sc8830_sdhci_probe(sc8830_sdhci_t *dev, uintptr_t base)
{
    uint32_t caps = sdhci_read32(base, SDHCI_CAPABILITIES);
    if (caps == 0x00000000u || caps == 0xFFFFFFFFu)
        return -1;
    dev->base = base;
    dev->caps = caps;
    dev->version = sdhci_read16(base, SDHCI_HOST_VERSION);
    return 0;
}

int sc8830_sdhci_reset(sc8830_sdhci_t *dev, uint8_t mask)
{
    uint32_t loops;
    sdhci_write8(dev->base, SDHCI_SOFTWARE_RESET, mask);
    for (loops = 0; loops < 100000u; loops++) {
        if ((sdhci_read8(dev->base, SDHCI_SOFTWARE_RESET) & mask) == 0u)
            return 0;
    }
    return -1;
}
