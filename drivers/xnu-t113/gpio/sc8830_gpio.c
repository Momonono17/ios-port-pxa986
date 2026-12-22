/* Spreadtrum SC8830 Digital GPIO driver for XNU (SM-T113 goyavewifi).
 *
 * Digital GPIO base: 0x40280000 (banks of 16 GPIOs, 0x80 stride per bank).
 * Pinmux base:       0x402A0000.
 * Notable SM-T113 GPIOs: Home key = 113, Touch IRQ = 82.
 */

#include <stdint.h>

#define SC8830_GPIO_BASE        0x40280000u
#define SC8830_PINMUX_BASE      0x402A0000u

#define SPRD_GPIO_DATA          0x00u
#define SPRD_GPIO_DMSK          0x04u
#define SPRD_GPIO_DIR           0x08u
#define SPRD_GPIO_IS            0x0Cu
#define SPRD_GPIO_IBE           0x10u
#define SPRD_GPIO_IEV           0x14u
#define SPRD_GPIO_IE            0x18u
#define SPRD_GPIO_RIS           0x1Cu
#define SPRD_GPIO_MIS           0x20u
#define SPRD_GPIO_IC            0x24u

#define GPIO_BANK_STRIDE        0x80u

static inline uintptr_t gpio_bank_base(uint32_t gpio)
{
    return SC8830_GPIO_BASE + (gpio >> 4) * GPIO_BANK_STRIDE;
}

int sc8830_gpio_read(uint32_t gpio)
{
    uintptr_t bank = gpio_bank_base(gpio);
    uint32_t bit = 1u << (gpio & 0xFu);
    return (*(volatile uint32_t *)(bank + SPRD_GPIO_DATA) & bit) ? 1 : 0;
}

void sc8830_gpio_set_dir(uint32_t gpio, int output)
{
    uintptr_t bank = gpio_bank_base(gpio);
    uint32_t bit = 1u << (gpio & 0xFu);
    volatile uint32_t *dir = (volatile uint32_t *)(bank + SPRD_GPIO_DIR);
    if (output)
        *dir |= bit;
    else
        *dir &= ~bit;
}
