/* BT532 touch controller driver for the PXA986 (XNU).
 *
 * The Tab 3 Lite 7.0 (T110) uses a BT532 capacitive controller on I2C1 at
 * address 0x20, with its interrupt on GPIO94 (T110 kernel: drivers/input/
 * touchscreen/bt532_ts.c and arch/arm/mach-mmp/board-goya-input.c).
 *
 * This file is the part that does not depend on the XNU version: the register
 * protocol, the touch report decoding, and the interrupt handshake. The I2C
 * transfers are passed in through a small bus interface, so the same code
 * works on the tablet and against a fake bus in the host test.
 *
 * Protocol used here (BT532 register map, as in the T110 driver):
 *   0x01  firmware version (2 bytes, big endian)
 *   0x02  touch report: 1 byte count, then 5 bytes per point
 *   0xE0  reset
 *   0xE4  interrupt clear
 *   0xE5  power state
 * A point is: status (bit 7 = valid, bits 3:0 = id), x low, x high,
 * y low, y high — 12-bit coordinates, plus the panel's max values.
 *
 * Verification status: never run on the tablet. The panel resolution is
 * assumed to be 800x480 until the touch max values are read from the
 * controller.
 */

#include <stdint.h>
#include <stddef.h>

#define BT532_I2C_ADDR        0x20u
#define BT532_MAX_POINTS      10u
#define BT532_POINT_BYTES     5u

#define BT532_REG_VERSION     0x01u
#define BT532_REG_REPORT      0x02u
#define BT532_REG_RESET       0xE0u
#define BT532_REG_INT_CLEAR   0xE4u
#define BT532_REG_POWER       0xE5u

#define BT532_POWER_ACTIVE    0x01u
#define BT532_POWER_SLEEP     0x03u

typedef struct {
    int (*read)(void *ctx, uint8_t reg, uint8_t *buf, uint32_t len);
    int (*write)(void *ctx, uint8_t reg, const uint8_t *buf, uint32_t len);
    void *ctx;
} bt532_bus_t;

typedef struct {
    uint8_t id;
    uint16_t x;
    uint16_t y;
    uint8_t pressure;           /* not reported by this controller: 0 */
} bt532_point_t;

typedef struct {
    bt532_bus_t bus;
    uint16_t max_x;
    uint16_t max_y;
    uint16_t version;
    uint8_t last_count;
} bt532_t;

/* Bring the controller up: read the version (this also proves the bus works),
 * then put it in active mode. Returns 0, or -1. */
static int bt532_init(bt532_t *t, const bt532_bus_t *bus)
{
    uint8_t v[2];
    uint8_t pwr = BT532_POWER_ACTIVE;

    t->bus = *bus;
    t->max_x = 800;
    t->max_y = 480;
    t->last_count = 0;

    if (t->bus.read(t->bus.ctx, BT532_REG_VERSION, v, sizeof(v)) < 0)
        return -1;
    t->version = (uint16_t)((v[0] << 8) | v[1]);

    if (t->bus.write(t->bus.ctx, BT532_REG_POWER, &pwr, 1) < 0)
        return -1;
    return 0;
}

/* Read one report and decode it. Returns the number of points decoded
 * (0 = finger lifted), or -1 if the bus failed. */
static int bt532_read_points(bt532_t *t, bt532_point_t *points, uint32_t max_points)
{
    uint8_t buf[1 + BT532_MAX_POINTS * BT532_POINT_BYTES];
    uint32_t count, i;

    if (t->bus.read(t->bus.ctx, BT532_REG_REPORT, buf, 1) < 0)
        return -1;

    count = buf[0] & 0x0Fu;
    if (count == 0u) {
        t->last_count = 0;
        return 0;
    }
    if (count > BT532_MAX_POINTS)
        count = BT532_MAX_POINTS;
    if (count > max_points)
        count = max_points;

    if (t->bus.read(t->bus.ctx, BT532_REG_REPORT, buf, 1u + count * BT532_POINT_BYTES) < 0)
        return -1;

    for (i = 0; i < count; i++) {
        const uint8_t *p = &buf[1u + i * BT532_POINT_BYTES];

        points[i].id = (uint8_t)(p[0] & 0x0Fu);
        points[i].x = (uint16_t)(p[1] | ((uint16_t)(p[2] & 0x0Fu) << 8));
        points[i].y = (uint16_t)(p[3] | ((uint16_t)(p[4] & 0x0Fu) << 8));
        points[i].pressure = 0;
    }
    t->last_count = (uint8_t)count;
    return (int)count;
}

/* Interrupt acknowledgement: the controller holds the line until this write. */
static int bt532_ack_interrupt(bt532_t *t)
{
    uint8_t v = 0;

    return t->bus.write(t->bus.ctx, BT532_REG_INT_CLEAR, &v, 1);
}

static int bt532_sleep(bt532_t *t)
{
    uint8_t v = BT532_POWER_SLEEP;

    return t->bus.write(t->bus.ctx, BT532_REG_POWER, &v, 1);
}

#if defined(PXA986_WITH_XNU)
/*
 * HOOK(IOService): `class PXA986Touch : public IOService` (or an IOHIDDevice
 *   on a newer tree), started from the I2C bus service.
 * HOOK(interrupt): GPIO94 edge (both, active low on this board) through the
 *   GPIO provider; the handler calls bt532_read_points() then
 *   bt532_ack_interrupt().
 * HOOK(panel): max_x/max_y must be read from the controller once the exact
 *   panel variant is known, not left at 800x480.
 */
#endif /* PXA986_WITH_XNU */
