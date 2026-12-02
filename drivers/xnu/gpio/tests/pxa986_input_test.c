/* Host self-tests for the GPIO, I2C and BT532 layers.
 *
 * One test binary for the three small drivers, because they are checked the
 * same way: fake register files (or a fake bus) and the code that would
 * otherwise only be exercised on the tablet.
 *
 * What it checks:
 *   - GPIO: alternate function packing, direction, set/clear, read, edge
 *     detection, edge clear, and the bank split for a pin above 63
 *   - I2C: unit init, address in ISAR, a write of register+data, a read of
 *     register then bytes, NAK and bus-error reporting
 *   - BT532: version read, active-mode write, a 1-point report decoded with
 *     the right x/y, a lift (0 points), and the interrupt clear
 *
 * Build (from drivers/xnu):
 *   cc -DPXA986_GPIO_HOST -DPXA986_I2C_HOST \
 *      gpio/pxa986_gpio.c i2c/pxa986_i2c.c touch/bt532.c \
 *      gpio/tests/pxa986_input_test.c -o t
 */
#include <stdio.h>
#include <string.h>
#include <stdint.h>

/* The test lives in gpio/tests/, so the three drivers are two levels up. */
#include "../../gpio/pxa986_gpio.c"
#include "../../i2c/pxa986_i2c.c"
#include "../../touch/bt532.c"

/* ---- fake GPIO ------------------------------------------------------- */

static uint32_t gpio_regs[0x80];
static uint32_t gpio_level;         /* what GPLR returns */
static uint32_t gpio_level_bank;    /* which bank gpio_level applies to */

uint32_t gpio_rd(pxa_gpio_t *g, uint32_t off)
{
    (void)g;
    /* Level registers of banks 0..2 are at 0x00, 0x04, 0x08 on this SoC. */
    if (off <= 0x08u)
        return ((off / 4u) == gpio_level_bank) ? gpio_level : 0u;
    return gpio_regs[off / 4u];
}

void gpio_wr(pxa_gpio_t *g, uint32_t off, uint32_t v)
{
    (void)g;
    gpio_regs[off / 4u] = v;
}

/* ---- fake I2C -------------------------------------------------------- */

static uint32_t i2c_regs[8];
static uint8_t i2c_tx[32];
static int i2c_tx_n;
static uint8_t i2c_rx[32];
static int i2c_rx_n;
static int i2c_rx_pos;
static int i2c_nak;
static int i2c_bus_error;
static uint32_t i2c_tb_cleared;     /* simulates the controller clearing TB */

uint32_t i2c_rd(pxa_i2c_t *b, uint32_t off)
{
    (void)b;
    if (off == I2C_ISR)
        return i2c_nak ? ISR_ACKNAK : (i2c_bus_error ? ISR_BE : 0u);
    if (off == I2C_ICR)
        return 0;                   /* TB always cleared: transfer done */
    if (off == I2C_IDBR)
        return i2c_rx_pos < i2c_rx_n ? i2c_rx[i2c_rx_pos++] : 0u;
    return i2c_regs[off / 4u];
}

void i2c_wr(pxa_i2c_t *b, uint32_t off, uint32_t v)
{
    (void)b;
    if (off == I2C_IDBR) {
        if (i2c_tx_n < (int)sizeof(i2c_tx))
            i2c_tx[i2c_tx_n++] = (uint8_t)v;
        return;
    }
    i2c_regs[off / 4u] = v;
}

/* ---- test helpers ---------------------------------------------------- */

static int failures;

static void expect(int cond, const char *what)
{
    printf("  %-58s %s\n", what, cond ? "ok" : "FAIL");
    if (!cond)
        failures++;
}

/* BT532 bus backed by the fake I2C bytes. */
static int bus_read(void *ctx, uint8_t reg, uint8_t *buf, uint32_t len)
{
    (void)ctx;
    (void)reg;
    if ((int)len > i2c_rx_n)
        return -1;
    /* A new I2C transaction starts at the beginning of the data. */
    memcpy(buf, &i2c_rx[0], len);
    i2c_rx_pos = (int)len;
    return 0;
}

static int bus_write(void *ctx, uint8_t reg, const uint8_t *buf, uint32_t len)
{
    (void)ctx;
    (void)buf;
    (void)len;
    i2c_tx[i2c_tx_n++] = reg;
    return 0;
}

int main(void)
{
    printf("PXA986 GPIO / I2C / BT532 host self-test\n");

    /* --- GPIO -------------------------------------------------------- */
    memset(gpio_regs, 0, sizeof(gpio_regs));
    gpio_level = 0;
    {
        pxa_gpio_t g;

        g.base = gpio_regs;

        /* Pin 87 is in GAFR2_U (pins 80..95), at bit (87 - 80) * 2 = 14. */
        gpio_set_function(&g, 87, 1);          /* SCL: AF1 */
        expect((gpio_rd(&g, GPIO_GAFR2_U) >> 14) & 3u, "pin 87 AF1 is written");
        gpio_set_function(&g, 87, 2);          /* change it, then back */
        expect(((gpio_rd(&g, GPIO_GAFR2_U) >> 14) & 3u) == 2u, "pin 87 AF is replaceable");
        expect((gpio_rd(&g, GPIO_GAFR2_U) & (1u << 16)) == 0u, "the AF field is 2 bits wide");

        gpio_set_output(&g, 12);
        expect(gpio_rd(&g, GPIO_GPDR(0)) & (1u << 12), "output direction set");
        gpio_set_input(&g, 12);
        expect(!(gpio_rd(&g, GPIO_GPDR(0)) & (1u << 12)), "input direction set");

        gpio_write(&g, 12, 1);
        expect(gpio_regs[GPIO_GPSR(0) / 4u] & (1u << 12), "set high uses GPSR");
        gpio_write(&g, 12, 0);
        expect(gpio_regs[GPIO_GPCR(0) / 4u] & (1u << 12), "set low uses GPCR");

        gpio_level_bank = 0;                   /* bit 6 high, but in bank 0 */
        gpio_level = 1u << 6;
        expect(gpio_read(&g, 70) == 0, "pin 70 reads from its own bank");
        gpio_level_bank = 2;                   /* pin 70 is bit 6 of bank 2 */
        expect(gpio_read(&g, 70) == 1, "pin 70 high is seen");

        gpio_set_edge(&g, 94, 3);
        expect(gpio_rd(&g, GPIO_GRER(2)) & (1u << (94 & 31u)), "rising edge enabled");
        expect(gpio_rd(&g, GPIO_GFER(2)) & (1u << (94 & 31u)), "falling edge enabled");
        gpio_edge_clear(&g, 94);
        expect(gpio_rd(&g, GPIO_GEDR(2)) & (1u << (94 & 31u)), "edge clear writes 1 to GEDR");
    }

    /* --- I2C --------------------------------------------------------- */
    memset(i2c_regs, 0, sizeof(i2c_regs));
    i2c_tx_n = 0;
    i2c_rx_n = 0;
    i2c_rx_pos = 0;
    i2c_nak = 0;
    i2c_bus_error = 0;
    {
        pxa_i2c_t b;
        const uint8_t data[2] = { 0x12, 0x34 };

        expect(i2c_init(&b, 0, 0x20, 0) == 0, "I2C unit initialises");
        expect(i2c_rd(&b, I2C_ISAR) == (0x20u << 1), "slave address is in ISAR (bits 7:1)");
        expect(i2c_regs[I2C_ICR / 4u] & ICR_IUE, "unit enabled");
        expect(i2c_regs[I2C_ICR / 4u] & ICR_MA, "master mode set");

        i2c_tx_n = 0;
        expect(i2c_write_regs(&b, 0x02, data, 2) == 0, "register write succeeds");
        expect(i2c_tx_n == 4 && i2c_tx[0] == (0x20u << 1) && i2c_tx[1] == 0x02 &&
               i2c_tx[2] == 0x12 && i2c_tx[3] == 0x34,
               "write sends addr, register, then data");

        i2c_rx_n = 3;
        i2c_rx[0] = 0xAA;
        i2c_rx[1] = 0xBB;
        i2c_rx[2] = 0xCC;
        i2c_rx_pos = 0;
        {
            uint8_t out[3];

            expect(i2c_read_regs(&b, 0x02, out, 3) == 0, "register read succeeds");
            expect(out[0] == 0xAA && out[2] == 0xCC, "read returns the bytes in order");
        }

        i2c_nak = 1;
        expect(i2c_write_regs(&b, 0x02, data, 1) == -1, "a NAK is reported as a failure");
        i2c_nak = 0;
        i2c_bus_error = 1;
        expect(i2c_write_regs(&b, 0x02, data, 1) == -1, "a bus error is reported");
        i2c_bus_error = 0;
    }

    /* --- BT532 ------------------------------------------------------- */
    {
        bt532_t t;
        bt532_bus_t bus;
        bt532_point_t points[BT532_MAX_POINTS];
        int n;

        bus.read = bus_read;
        bus.write = bus_write;
        bus.ctx = NULL;

        i2c_rx_n = 2;
        i2c_rx[0] = 0x01;                   /* version 0x0110 */
        i2c_rx[1] = 0x10;
        i2c_rx_pos = 0;
        i2c_tx_n = 0;
        expect(bt532_init(&t, &bus) == 0, "BT532 initialises");
        expect(t.version == 0x0110u, "firmware version decoded");
        expect(i2c_tx_n >= 1 && i2c_tx[i2c_tx_n - 1] == BT532_REG_POWER,
               "active mode is written to the power register");

        /* One point at x=0x123, y=0x0AB */
        i2c_rx_n = 1 + BT532_POINT_BYTES;
        i2c_rx[0] = 1;                      /* count */
        i2c_rx[1] = 0x80;                   /* status: valid, id 0 */
        i2c_rx[2] = 0x23;                   /* x low */
        i2c_rx[3] = 0x01;                   /* x high nibble */
        i2c_rx[4] = 0xAB;                   /* y low */
        i2c_rx[5] = 0x00;                   /* y high nibble */
        i2c_rx_pos = 0;
        n = bt532_read_points(&t, points, BT532_MAX_POINTS);
        expect(n == 1, "one point decoded");
        expect(points[0].x == 0x123u, "x decoded");
        expect(points[0].y == 0x0ABu, "y decoded");

        i2c_rx_n = 1;
        i2c_rx[0] = 0;                      /* finger lifted */
        i2c_rx_pos = 0;
        expect(bt532_read_points(&t, points, BT532_MAX_POINTS) == 0, "a lift is zero points");

        i2c_tx_n = 0;
        expect(bt532_ack_interrupt(&t) == 0, "interrupt clear succeeds");
        expect(i2c_tx[i2c_tx_n - 1] == BT532_REG_INT_CLEAR, "clear goes to the right register");
    }

    printf("\n%s (%d failure%s)\n", failures ? "SELF-TEST FAILED" : "SELF-TEST OK",
           failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
