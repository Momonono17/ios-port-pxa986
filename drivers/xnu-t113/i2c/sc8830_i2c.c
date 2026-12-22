/* Spreadtrum SC8830 I2C controller driver for XNU (SM-T113 goyavewifi).
 *
 * I2C0: 0x70500000 (cameras)
 * I2C1: 0x70600000 (Melfas MMS touchscreen @ 0x48)
 * I2C2: 0x70700000 (K2HH accelerometer @ 0x1D)
 */

#include <stdint.h>

#define SC8830_I2C0_BASE    0x70500000u
#define SC8830_I2C1_BASE    0x70600000u
#define SC8830_I2C2_BASE    0x70700000u

#define SPRD_I2C_CTL        0x00u
#define SPRD_I2C_CMD        0x04u
#define SPRD_I2C_CLKD0      0x08u
#define SPRD_I2C_CLKD1      0x0Cu
#define SPRD_I2C_RST        0x10u
#define SPRD_I2C_CMD_BUF    0x14u
#define SPRD_I2C_STATUS     0x20u

#define I2C_CTL_EN          (1u << 0)
#define I2C_CTL_IE          (1u << 1)
#define I2C_STATUS_BUSY     (1u << 1)

typedef struct {
    uintptr_t base;
    uint32_t bus_khz;
} sc8830_i2c_t;

void sc8830_i2c_init(sc8830_i2c_t *bus, uintptr_t base, uint32_t src_clk_hz, uint32_t bus_khz)
{
    uint32_t div;
    bus->base = base;
    bus->bus_khz = bus_khz;

    *(volatile uint32_t *)(base + SPRD_I2C_RST) = 1u;
    *(volatile uint32_t *)(base + SPRD_I2C_RST) = 0u;

    div = src_clk_hz / (4u * bus_khz * 1000u) - 1u;
    *(volatile uint32_t *)(base + SPRD_I2C_CLKD0) = div & 0xFFFFu;
    *(volatile uint32_t *)(base + SPRD_I2C_CLKD1) = (div >> 16) & 0xFFFFu;
    *(volatile uint32_t *)(base + SPRD_I2C_CTL) = I2C_CTL_EN;
}
