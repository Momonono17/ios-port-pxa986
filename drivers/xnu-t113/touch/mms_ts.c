/* Melfas MMS touchscreen driver for SM-T113 (goyavewifi, SC8830).
 *
 * Replaces T110's Zinitix BT532 driver.
 * From sprd-scx35_goyavewifi_rev04.dts:
 *   I2C1 (0x70600000), address 0x48, IRQ GPIO 82, 1024x600.
 */

#include <stdint.h>
#include <stddef.h>

#define MMS_TS_I2C_ADDR     0x48u
#define MMS_TS_IRQ_GPIO     82u
#define MMS_TS_MAX_X        1024u
#define MMS_TS_MAX_Y        600u
#define MMS_MAX_FINGERS     10u

#define MMS_REG_EVENT_SZ    0x0Fu
#define MMS_REG_EVENT_PKT   0x10u
#define MMS_REG_FW_VER      0xE1u

typedef struct {
    int (*read)(void *ctx, uint8_t reg, uint8_t *buf, uint32_t len);
    int (*write)(void *ctx, uint8_t reg, const uint8_t *buf, uint32_t len);
    void *ctx;
} mms_bus_t;

typedef struct {
    uint8_t id;
    uint16_t x;
    uint16_t y;
    uint8_t pressure;
    uint8_t state;
} mms_point_t;

typedef struct {
    mms_bus_t bus;
    uint16_t max_x;
    uint16_t max_y;
    uint8_t fw_ver;
} mms_ts_t;

int mms_ts_init(mms_ts_t *ts, mms_bus_t bus)
{
    uint8_t ver = 0;
    ts->bus = bus;
    ts->max_x = MMS_TS_MAX_X;
    ts->max_y = MMS_TS_MAX_Y;
    if (ts->bus.read && ts->bus.read(ts->bus.ctx, MMS_REG_FW_VER, &ver, 1) == 0)
        ts->fw_ver = ver;
    return 0;
}

int mms_ts_poll(mms_ts_t *ts, mms_point_t *pts, uint32_t max_pts)
{
    uint8_t sz = 0;
    uint8_t buf[60];
    uint32_t i, count;

    if (!ts->bus.read || ts->bus.read(ts->bus.ctx, MMS_REG_EVENT_SZ, &sz, 1) != 0)
        return -1;
    if (sz == 0 || sz > sizeof(buf))
        return 0;
    if (ts->bus.read(ts->bus.ctx, MMS_REG_EVENT_PKT, buf, sz) != 0)
        return -1;

    count = sz / 6u;
    if (count > max_pts)
        count = max_pts;
    for (i = 0; i < count; i++) {
        const uint8_t *p = &buf[i * 6u];
        pts[i].id = p[0] & 0x0Fu;
        pts[i].state = (p[0] >> 4) & 0x0Fu;
        pts[i].x = (uint16_t)(((p[1] & 0x0Fu) << 8) | p[2]);
        pts[i].y = (uint16_t)(((p[1] >> 4) << 8) | p[3]);
        pts[i].pressure = p[4];
    }
    return (int)count;
}
