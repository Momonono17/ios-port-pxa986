/* PXA986 I2C (CI2C) master: polled transfers, enough for the touch controller
 * and the VX5B3D display bridge.
 *
 * Register layer only, host testable. The PXA I2C block is a simple
 * byte-oriented master: write a start, the address, the data, then read the
 * result back from the control register.
 *
 * Register layout (PXA3xx/PXA98x I2C, as in the T110 kernel's i2c-pxa.c):
 *   IBMR   +0x00  bus monitor
 *   IDBR   +0x08  data buffer (byte in/out)
 *   ICR    +0x0C  control (start, stop, ack, address, slave address in bits)
 *   ISR    +0x10  status (unit busy, ACK/NACK, bus error)
 *   ISAR   +0x14  slave address (7-bit, bits 7:1)
 *
 * Bases from the T110 kernel (notes/registres-pxa986.md):
 *   I2C0 0xD4011000, I2C1 0xD4010800, I2C2 0xD4037000.
 *   The touch controller (BT532) is on I2C1 at address 0x20, SCL GPIO87,
 *   SDA GPIO88.
 *
 * Verification status: never run on the tablet.
 */

#include <stdint.h>
#include <stddef.h>

#define I2C_IBMR   0x00u
#define I2C_IDBR   0x08u
#define I2C_ICR    0x0Cu
#define I2C_ISR    0x10u
#define I2C_ISAR   0x14u

/* ICR bits */
#define ICR_START      (1u << 0)
#define ICR_STOP       (1u << 1)
#define ICR_ACKNAK     (1u << 2)   /* 0 = ACK on read, 1 = NAK */
#define ICR_TB         (1u << 3)   /* transfer byte */
#define ICR_MA         (1u << 4)   /* master mode */
#define ICR_SCLE       (1u << 5)   /* clock enable */
#define ICR_IUE        (1u << 6)   /* unit enable */
#define ICR_GCD        (1u << 7)   /* general call disable */
#define ICR_UR         (1u << 14)  /* unit reset */
#define ICR_FM         (1u << 15)  /* fast mode (400 kHz) */
#define ICR_SADIE      (1u << 16)
#define ICR_ALDIE      (1u << 17)
#define ICR_SSDIE      (1u << 18)
#define ICR_BEIE       (1u << 19)
#define ICR_IRFIE      (1u << 20)
#define ICR_ITEIE      (1u << 21)
#define ICR_GCD_BIT    7u

/* ISR bits */
#define ISR_RWM        (1u << 0)
#define ISR_ACKNAK     (1u << 1)   /* 1 = NAK received */
#define ISR_UB         (1u << 2)   /* unit busy */
#define ISR_IBB        (1u << 3)   /* bus busy */
#define ISR_SSD        (1u << 4)   /* slave stop detected */
#define ISR_ALD        (1u << 5)   /* arbitration lost */
#define ISR_ITE        (1u << 6)   /* transmit empty */
#define ISR_IRF        (1u << 7)   /* receive full */
#define ISR_ISD        (1u << 8)   /* slave address detected */
#define ISR_BE         (1u << 9)   /* bus error */
#define ISR_UB_BIT     2u
#define ISR_IBB_BIT    3u

typedef struct {
    volatile uint32_t *base;
    uint32_t slave;                 /* 7-bit address */
} pxa_i2c_t;

#ifdef PXA986_I2C_HOST
uint32_t i2c_rd(pxa_i2c_t *b, uint32_t off);
void     i2c_wr(pxa_i2c_t *b, uint32_t off, uint32_t v);
#else
static inline uint32_t i2c_rd(pxa_i2c_t *b, uint32_t off) { return b->base[off / 4u]; }
static inline void i2c_wr(pxa_i2c_t *b, uint32_t off, uint32_t v) { b->base[off / 4u] = v; }
#endif

/* Wait for the unit to become idle (no byte in progress, bus free).
 * Returns 0, or -1 on timeout. */
static int i2c_wait_idle(pxa_i2c_t *b, uint32_t loops)
{
    while (loops--) {
        uint32_t isr = i2c_rd(b, I2C_ISR);

        if (!(isr & ISR_UB) && !(isr & ISR_IBB))
            return 0;
    }
    return -1;
}

/* Bring the block up in master mode, 100 or 400 kHz. Returns 0, or -1 if the
 * block does not answer (all ones/zeros) or never leaves reset. */
static int i2c_init(pxa_i2c_t *b, uint32_t phys_base, uint32_t slave, int fast)
{
    b->base = (volatile uint32_t *)(uintptr_t)phys_base;
    b->slave = slave & 0x7Fu;

    i2c_wr(b, I2C_ICR, ICR_UR);
    if (i2c_wait_idle(b, 10000u) < 0 && !(i2c_rd(b, I2C_ICR) & ICR_UR))
        return -1;

    i2c_wr(b, I2C_ISAR, b->slave << 1);
    i2c_wr(b, I2C_ICR, ICR_IUE | ICR_SCLE | ICR_MA | (fast ? ICR_FM : 0u));
    return 0;
}

/* Send one byte, optionally with START and STOP. Returns 0 on success, -1 on
 * NAK or bus error, -2 on timeout. */
static int i2c_put_byte(pxa_i2c_t *b, uint8_t byte, int start, int stop, uint32_t loops)
{
    uint32_t icr = ICR_IUE | ICR_SCLE | ICR_MA | ICR_TB;

    if (start)
        icr |= ICR_START;
    if (stop)
        icr |= ICR_STOP;

    i2c_wr(b, I2C_IDBR, byte);
    i2c_wr(b, I2C_ICR, icr);

    while (loops--) {
        uint32_t isr = i2c_rd(b, I2C_ISR);

        if (isr & ISR_BE)
            return -1;
        if (isr & ISR_ALD)
            return -1;
        if (isr & ISR_ACKNAK)
            return -1;                      /* NAK: nobody there */
        if (!(i2c_rd(b, I2C_ICR) & ICR_TB))
            return 0;                       /* transfer complete */
    }
    return -2;
}

/* Read one byte. ack = 1 for "more bytes follow". */
static int i2c_get_byte(pxa_i2c_t *b, uint8_t *out, int start, int stop, int ack, uint32_t loops)
{
    uint32_t icr = ICR_IUE | ICR_SCLE | ICR_MA | ICR_TB;

    if (start)
        icr |= ICR_START;
    if (stop)
        icr |= ICR_STOP;
    if (!ack)
        icr |= ICR_ACKNAK;

    i2c_wr(b, I2C_ICR, icr);
    while (loops--) {
        uint32_t isr = i2c_rd(b, I2C_ISR);

        if (isr & ISR_BE)
            return -1;
        if (!(i2c_rd(b, I2C_ICR) & ICR_TB)) {
            *out = (uint8_t)(i2c_rd(b, I2C_IDBR) & 0xFFu);
            return 0;
        }
    }
    return -2;
}

/* Write a register of a device: START, addr+W, reg, data..., STOP. */
static int i2c_write_regs(pxa_i2c_t *b, uint8_t reg, const uint8_t *data, uint32_t len)
{
    uint32_t i;
    int rc;

    if ((rc = i2c_put_byte(b, (uint8_t)(b->slave << 1), 1, 0, 100000u)) < 0)
        return rc;
    if ((rc = i2c_put_byte(b, reg, 0, 0, 100000u)) < 0)
        return rc;
    for (i = 0; i < len; i++) {
        int last = (i + 1u == len);

        if ((rc = i2c_put_byte(b, data[i], 0, last, 100000u)) < 0)
            return rc;
    }
    return 0;
}

/* Read `len` bytes from a register: START, addr+W, reg, START, addr+R, data... */
static int i2c_read_regs(pxa_i2c_t *b, uint8_t reg, uint8_t *data, uint32_t len)
{
    uint32_t i;
    int rc;

    if ((rc = i2c_put_byte(b, (uint8_t)(b->slave << 1), 1, 0, 100000u)) < 0)
        return rc;
    if ((rc = i2c_put_byte(b, reg, 0, 0, 100000u)) < 0)
        return rc;
    if ((rc = i2c_put_byte(b, (uint8_t)((b->slave << 1) | 1u), 1, 0, 100000u)) < 0)
        return rc;
    for (i = 0; i < len; i++) {
        int last = (i + 1u == len);

        if ((rc = i2c_get_byte(b, &data[i], 0, last, !last, 100000u)) < 0)
            return rc;
    }
    return 0;
}

#if defined(PXA986_WITH_XNU)
/*
 * HOOK(IOService): an I2C bus service other drivers look up by base address.
 * HOOK(pins): GPIO87/88 must be muxed to I2C1 (alternate function 1) before
 *   the first transfer; the bootloader may already have done it.
 * HOOK(interrupt): the polled path above is enough for touch and backlight;
 *   a real interrupt is only needed for high-rate devices.
 */
#endif /* PXA986_WITH_XNU */
