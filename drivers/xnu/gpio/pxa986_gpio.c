/* PXA986 GPIO block: pin mux, direction, level, edge detect.
 *
 * Register layer only (no XNU dependency): the touch driver, the backlight and
 * the SD card detect all need these few operations, and they are the first
 * thing that has to be right on a new SoC.
 *
 * Layout (PXA3xx/PXA98x GPIO, as used by the T110 kernel's gpio-pxa.c):
 *   GPLR  +0x00  level read, 4 banks of 32 pins
 *   GPDR  +0x0C  direction (1 = output)
 *   GPSR  +0x18  set output high
 *   GPCR  +0x24  set output low
 *   GRER  +0x30  rising edge detect
 *   GFER  +0x3C  falling edge detect
 *   GEDR  +0x48  edge detect status (write 1 to clear)
 *   GAFR0 +0x54  alternate function, 2 bits per pin, banks 0..2
 *
 * Pins from the T110 kernel (notes/registres-pxa986.md):
 *   touch IRQ GPIO94, touch I2C SCL GPIO87 / SDA GPIO88.
 *
 * Verification status: never run on the tablet; the offsets are the
 * documented PXA GPIO layout.
 */

#include <stdint.h>
#include <stddef.h>

#define GPIO_BANK_SHIFT   5u        /* 32 pins per bank */
#define GPIO_PIN_MASK     31u
#define GPIO_BANKS        4u

#define GPIO_GPLR(b)      (0x00u + (b) * 4u)
#define GPIO_GPDR(b)      (0x0Cu + (b) * 4u)
#define GPIO_GPSR(b)      (0x18u + (b) * 4u)
#define GPIO_GPCR(b)      (0x24u + (b) * 4u)
#define GPIO_GRER(b)      (0x30u + (b) * 4u)
#define GPIO_GFER(b)      (0x3Cu + (b) * 4u)
#define GPIO_GEDR(b)      (0x48u + (b) * 4u)
#define GPIO_GAFR0_L      0x54u
#define GPIO_GAFR0_U      0x58u
#define GPIO_GAFR1_L      0x5Cu
#define GPIO_GAFR1_U      0x60u
#define GPIO_GAFR2_L      0x64u
#define GPIO_GAFR2_U      0x68u

typedef struct {
    volatile uint32_t *base;
} pxa_gpio_t;

#ifdef PXA986_GPIO_HOST
uint32_t gpio_rd(pxa_gpio_t *g, uint32_t off);
void     gpio_wr(pxa_gpio_t *g, uint32_t off, uint32_t v);
#else
static inline uint32_t gpio_rd(pxa_gpio_t *g, uint32_t off) { return g->base[off / 4u]; }
static inline void gpio_wr(pxa_gpio_t *g, uint32_t off, uint32_t v) { g->base[off / 4u] = v; }
#endif

static uint32_t gpio_bank(uint32_t pin) { return pin >> GPIO_BANK_SHIFT; }
static uint32_t gpio_bit(uint32_t pin)  { return 1u << (pin & GPIO_PIN_MASK); }

/* Alternate-function register and shift for a pin (2 bits per pin). */
static uint32_t gpio_afr_reg(uint32_t pin)
{
    static const uint32_t banks[3] = { GPIO_GAFR0_L, GPIO_GAFR0_U, GPIO_GAFR1_L };
    uint32_t b = gpio_bank(pin);

    if (b < 3u)
        return banks[b];
    return (pin < 96u) ? GPIO_GAFR1_U : GPIO_GAFR2_L;
}

static uint32_t gpio_afr_shift(uint32_t pin)
{
    uint32_t b = gpio_bank(pin);

    return (b < 3u) ? ((pin & GPIO_PIN_MASK) * 2u)
                    : (((pin - 96u) & GPIO_PIN_MASK) * 2u);
}

void gpio_set_function(pxa_gpio_t *g, uint32_t pin, uint32_t func)
{
    uint32_t reg = gpio_afr_reg(pin);
    uint32_t shift = gpio_afr_shift(pin);
    uint32_t v = gpio_rd(g, reg);

    v &= ~(3u << shift);
    v |= (func & 3u) << shift;
    gpio_wr(g, reg, v);
}

void gpio_set_output(pxa_gpio_t *g, uint32_t pin)
{
    uint32_t b = gpio_bank(pin);

    gpio_wr(g, GPIO_GPDR(b), gpio_rd(g, GPIO_GPDR(b)) | gpio_bit(pin));
}

void gpio_set_input(pxa_gpio_t *g, uint32_t pin)
{
    uint32_t b = gpio_bank(pin);

    gpio_wr(g, GPIO_GPDR(b), gpio_rd(g, GPIO_GPDR(b)) & ~gpio_bit(pin));
}

void gpio_write(pxa_gpio_t *g, uint32_t pin, int value)
{
    uint32_t b = gpio_bank(pin);
    uint32_t reg = value ? GPIO_GPSR(b) : GPIO_GPCR(b);

    gpio_wr(g, reg, gpio_bit(pin));
}

int gpio_read(pxa_gpio_t *g, uint32_t pin)
{
    return (gpio_rd(g, GPIO_GPLR(gpio_bank(pin))) & gpio_bit(pin)) != 0;
}

/* Edge detection: 1 = rising, 2 = falling, 3 = both, 0 = none. */
void gpio_set_edge(pxa_gpio_t *g, uint32_t pin, uint32_t edges)
{
    uint32_t b = gpio_bank(pin);
    uint32_t bit = gpio_bit(pin);
    uint32_t rer = gpio_rd(g, GPIO_GRER(b));
    uint32_t fer = gpio_rd(g, GPIO_GFER(b));

    rer = (edges & 1u) ? (rer | bit) : (rer & ~bit);
    fer = (edges & 2u) ? (fer | bit) : (fer & ~bit);
    gpio_wr(g, GPIO_GRER(b), rer);
    gpio_wr(g, GPIO_GFER(b), fer);
}

int gpio_edge_pending(pxa_gpio_t *g, uint32_t pin)
{
    return (gpio_rd(g, GPIO_GEDR(gpio_bank(pin))) & gpio_bit(pin)) != 0;
}

void gpio_edge_clear(pxa_gpio_t *g, uint32_t pin)
{
    uint32_t b = gpio_bank(pin);

    gpio_wr(g, GPIO_GEDR(b), gpio_bit(pin));    /* write 1 to clear */
}

#if defined(PXA986_WITH_XNU)
/*
 * HOOK(IOService): a small GPIO provider service other drivers can look up.
 * HOOK(pin mux): the pins the bootloader leaves in another function (the SD
 *   card detect and the touch IRQ are the first to check).
 */
#endif /* PXA986_WITH_XNU */
