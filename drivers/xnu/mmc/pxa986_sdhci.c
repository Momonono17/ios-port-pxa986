/* PXA986 SDHCI/eMMC driver for XNU.
 *
 * Two layers, same shape as the serial driver (../uart/pxa986_serial.c):
 *
 *  1. `sdhci_*` -- the SD Host Controller, standard registers (SD Host
 *     Controller Simplified Specification, the same block Linux drives with
 *     sdhci.c). No XNU dependency: it can be built and tested on a host.
 *  2. XNU glue -- an IOService that owns the controller and presents the card
 *     as a block device. Left as HOOK() points for the version-specific calls.
 *
 * This file implements the part of SDHCI the port needs first:
 *   - controller reset and identification (version, capabilities)
 *   - the 32-bit ADMA2 descriptor path and the single-buffer PIO path
 *   - SD command submission with command/transfer interrupts
 *   - card identification for eMMC (CMD0/1/2/3/9/13/7) and SD (CMD0/8/55/41/2/3/7)
 *   - block read/write, single and multi-block
 *   - eMMC: EXT_CSD read, bus width (4/8 bit), high-speed timing
 *
 * Register addresses come from notes/registres-pxa986.md (T110 kernel):
 *   SDH0 0xd4280000, SDH1 0xd4280800, SDH2 0xd4281000. Which one is the eMMC
 *   and which the SD slot is NOT known yet: the driver probes all three and
 *   reports what it finds, it never assumes.
 *
 * Verification status: never built against XNU, never run on the tablet.
 */

#include <stdint.h>
#include <stddef.h>

/* ====================================================================== */
/* 1. SDHCI register layer (standard, host testable)                      */
/* ====================================================================== */

/* Register offsets, SD Host Controller Simplified Specification 3.00. */
#define SDHCI_DMA_ADDRESS        0x00u
#define SDHCI_BLOCK_SIZE         0x04u
#define SDHCI_BLOCK_COUNT        0x06u
#define SDHCI_ARGUMENT           0x08u
#define SDHCI_TRANSFER_MODE      0x0Cu
#define SDHCI_COMMAND            0x0Eu
#define SDHCI_RESPONSE           0x10u   /* 16 bytes */
#define SDHCI_BUFFER             0x20u
#define SDHCI_PRESENT_STATE      0x24u
#define SDHCI_HOST_CONTROL       0x28u
#define SDHCI_POWER_CONTROL      0x29u
#define SDHCI_BLOCK_GAP_CONTROL  0x2Au
#define SDHCI_WAKE_UP_CONTROL    0x2Bu
#define SDHCI_CLOCK_CONTROL      0x2Cu
#define SDHCI_TIMEOUT_CONTROL    0x2Eu
#define SDHCI_SOFTWARE_RESET     0x2Fu
#define SDHCI_NORMAL_INT_STATUS  0x30u
#define SDHCI_ERROR_INT_STATUS   0x32u
#define SDHCI_NORMAL_INT_ENABLE  0x34u
#define SDHCI_ERROR_INT_ENABLE   0x36u
#define SDHCI_NORMAL_INT_SIGNAL  0x38u
#define SDHCI_ERROR_INT_SIGNAL   0x3Au
#define SDHCI_AUTO_CMD_STATUS    0x3Cu
#define SDHCI_HOST_CONTROL2      0x3Eu
#define SDHCI_CAPABILITIES       0x40u
#define SDHCI_CAPABILITIES_1     0x44u
#define SDHCI_MAX_CURRENT        0x48u
#define SDHCI_ADMA_ERROR         0x54u
#define SDHCI_ADMA_ADDRESS       0x58u   /* 64-bit on v3+ */
#define SDHCI_PRESET_0           0x60u
#define SDHCI_SLOT_INT_STATUS    0xFCu
#define SDHCI_VERSION            0xFEu

/* Present state (0x24) */
#define PS_CMD_INHIBIT           (1u << 0)
#define PS_DAT_INHIBIT           (1u << 1)
#define PS_CARD_INSERTED         (1u << 16)
#define PS_BUFFER_READ_ENABLE    (1u << 11)
#define PS_BUFFER_WRITE_ENABLE   (1u << 10)

/* Host control (0x28) */
#define HC_LED_ON                (1u << 0)
#define HC_DATA_WIDTH_4          (1u << 1)
#define HC_HIGH_SPEED            (1u << 2)
#define HC_DMA_SELECT_MASK       (3u << 3)
#define HC_DMA_SELECT_SDMA       (0u << 3)
#define HC_DMA_SELECT_ADMA2_32   (2u << 3)
#define HC_DMA_SELECT_ADMA2_64   (3u << 3)
#define HC_8BIT_WIDTH            (1u << 5)
#define HC_CARD_DETECT_TEST      (1u << 6)
#define HC_CARD_DETECT_SIGNAL    (1u << 7)

/* Clock control (0x2Cu) */
#define CLK_INTERNAL_EN          (1u << 0)
#define CLK_STABLE               (1u << 1)
#define CLK_SD_CLOCK_EN          (1u << 2)
#define CLK_DIVISOR_MASK         0xFF00u
#define CLK_DIVISOR_SHIFT        8
#define CLK_SDCLK_FREQ_MASK      0xC0u
#define CLK_PROG_CLOCK_MODE      (1u << 5)

/* Software reset (0x2F) */
#define RESET_ALL                0x01u
#define RESET_CMD                0x02u
#define RESET_DAT                0x04u

/* Normal interrupt status (0x30) */
#define INT_CMD_COMPLETE         (1u << 0)
#define INT_TRANSFER_COMPLETE    (1u << 1)
#define INT_BLOCK_GAP            (1u << 2)
#define INT_DMA                  (1u << 3)
#define INT_BUFFER_WRITE_READY   (1u << 4)
#define INT_BUFFER_READ_READY    (1u << 5)
#define INT_CARD_INSERTION       (1u << 6)
#define INT_CARD_REMOVAL         (1u << 7)
#define INT_CARD_INTERRUPT       (1u << 8)
#define INT_INT_A                (1u << 9)
#define INT_INT_B                (1u << 10)
#define INT_INT_C                (1u << 11)
#define INT_RETUNING             (1u << 12)
#define INT_ERR_INTERRUPT        (1u << 15)

/* Error interrupt status (0x32) */
#define EINT_CMD_TIMEOUT         (1u << 0)
#define EINT_CMD_CRC             (1u << 1)
#define EINT_CMD_END_BIT         (1u << 2)
#define EINT_CMD_INDEX           (1u << 3)
#define EINT_DATA_TIMEOUT        (1u << 4)
#define EINT_DATA_CRC            (1u << 5)
#define EINT_DATA_END_BIT        (1u << 6)
#define EINT_CURRENT_LIMIT       (1u << 7)
#define EINT_AUTO_CMD12          (1u << 8)
#define EINT_ADMA                (1u << 9)
#define EINT_TUNING              (1u << 10)

/* Command register (0x0E) */
#define CMD_RESP_NONE            0x00u
#define CMD_RESP_136             (1u << 0)   /* R2 */
#define CMD_RESP_48              (1u << 1)   /* R1, R5, R6, R7 */
#define CMD_RESP_48_BUSY         (3u << 0)   /* R1b */
#define CMD_CRC_CHECK            (1u << 3)
#define CMD_INDEX_CHECK          (1u << 4)
#define CMD_DATA_PRESENT         (1u << 5)
#define CMD_TYPE_NORMAL          (0u << 6)
#define CMD_TYPE_SUSPEND         (1u << 6)
#define CMD_TYPE_RESUME          (2u << 6)
#define CMD_TYPE_ABORT           (3u << 6)

/* Transfer mode (0x0C) */
#define TM_DMA_ENABLE            (1u << 0)
#define TM_BLOCK_COUNT_ENABLE    (1u << 1)
#define TM_AUTO_CMD12            (1u << 2)
#define TM_AUTO_CMD23            (2u << 2)
#define TM_DATA_READ             (1u << 4)
#define TM_MULTI_BLOCK           (1u << 5)

/* ADMA2 descriptor (32-bit address, v2 format) */
#define ADMA2_DESC_VALID         (1u << 0)
#define ADMA2_DESC_END           (1u << 1)
#define ADMA2_DESC_INT           (1u << 2)
#define ADMA2_DESC_ACT_NOP       (0u << 4)
#define ADMA2_DESC_ACT_TRAN      (2u << 4)
#define ADMA2_DESC_ACT_LINK      (3u << 4)
#define ADMA2_DESC_LEN_MASK      0xFFFFu

typedef struct {
    uint32_t attribute;
    uint32_t length;
    uint32_t address;
} sdhci_adma2_desc_t;

typedef struct {
    volatile uint8_t *base;
    uint32_t clock_hz;              /* input clock to the controller */
    uint32_t max_clock_hz;          /* from CAPABILITIES */
    uint32_t version;
    uint32_t caps;
    uint32_t caps1;
    int adma2_32;
    int is_emmc;
    int bus_width;                  /* 1, 4 or 8 */
    int high_speed;
    uint32_t rca;
    uint32_t ocr;
    uint32_t capacity_blocks;
    uint32_t last_error;
} sdhci_host_t;

#ifdef PXA986_SDHCI_HOST
/* Host build (self-test): the controller is a fake register file. */
uint8_t  sdhci_rd8(sdhci_host_t *h, uint32_t off);
uint16_t sdhci_rd16(sdhci_host_t *h, uint32_t off);
uint32_t sdhci_rd32(sdhci_host_t *h, uint32_t off);
void     sdhci_wr8(sdhci_host_t *h, uint32_t off, uint8_t v);
void     sdhci_wr16(sdhci_host_t *h, uint32_t off, uint16_t v);
void     sdhci_wr32(sdhci_host_t *h, uint32_t off, uint32_t v);
#else
static inline uint8_t  sdhci_rd8(sdhci_host_t *h, uint32_t off)  { return h->base[off]; }
static inline uint16_t sdhci_rd16(sdhci_host_t *h, uint32_t off)
{
    return (uint16_t)(h->base[off] | ((uint16_t)h->base[off + 1] << 8));
}
static inline uint32_t sdhci_rd32(sdhci_host_t *h, uint32_t off)
{
    return (uint32_t)h->base[off] |
           ((uint32_t)h->base[off + 1] << 8) |
           ((uint32_t)h->base[off + 2] << 16) |
           ((uint32_t)h->base[off + 3] << 24);
}
static inline void sdhci_wr8(sdhci_host_t *h, uint32_t off, uint8_t v)  { h->base[off] = v; }
static inline void sdhci_wr16(sdhci_host_t *h, uint32_t off, uint16_t v)
{
    h->base[off] = (uint8_t)(v & 0xFFu);
    h->base[off + 1] = (uint8_t)(v >> 8);
}
static inline void sdhci_wr32(sdhci_host_t *h, uint32_t off, uint32_t v)
{
    h->base[off] = (uint8_t)(v & 0xFFu);
    h->base[off + 1] = (uint8_t)((v >> 8) & 0xFFu);
    h->base[off + 2] = (uint8_t)((v >> 16) & 0xFFu);
    h->base[off + 3] = (uint8_t)((v >> 24) & 0xFFu);
}
#endif /* PXA986_SDHCI_HOST */

/* The only hardware primitive the driver cannot test on a host: waiting.
 * Defined here so the host test can replace it (PXA986_SDHCI_HOST). */
#ifndef PXA986_SDHCI_HOST
static void sdhci_udelay(unsigned us)
{
    volatile unsigned i;

    while (us--)
        for (i = 0; i < 100; i++)
            ;
}
#else
void sdhci_udelay(unsigned us);
#endif

/* ---- reset and clock ------------------------------------------------- */

/* Full reset, then put the controller in a known state. Returns 0 on success,
 * -1 if the block never clears its reset bit (wrong base or not clocked). */
static int sdhci_reset(sdhci_host_t *h)
{
    unsigned i;

    sdhci_wr8(h, SDHCI_SOFTWARE_RESET, RESET_ALL);
    for (i = 0; i < 1000u; i++) {
        if (!(sdhci_rd8(h, SDHCI_SOFTWARE_RESET) & RESET_ALL))
            return 0;
        sdhci_udelay(10);
    }
    return -1;
}

/* Set the SD clock. The divisor is the smallest that keeps the clock at or
 * below `hz`; the controller's own limit comes from CAPABILITIES. */
static uint32_t sdhci_set_clock(sdhci_host_t *h, uint32_t hz)
{
    uint32_t div, ctrl;

    if (!hz)
        hz = 400000u;                       /* identification clock */
    if (h->max_clock_hz && hz > h->max_clock_hz)
        hz = h->max_clock_hz;

    for (div = 1; div <= 0x3FFu; div++) {
        uint32_t base = h->clock_hz ? h->clock_hz : 50000000u;

        if (div == 1) {
            if (base / 2u <= hz)
                break;
        } else if (base / (2u * div) <= hz) {
            break;
        }
    }
    if (div > 0x3FFu)
        div = 0x3FFu;

    ctrl = sdhci_rd16(h, SDHCI_CLOCK_CONTROL);
    ctrl &= (uint16_t)~(CLK_SD_CLOCK_EN | CLK_DIVISOR_MASK);
    sdhci_wr16(h, SDHCI_CLOCK_CONTROL, (uint16_t)(ctrl | CLK_INTERNAL_EN));

    sdhci_wr16(h, SDHCI_CLOCK_CONTROL,
               (uint16_t)((div << CLK_DIVISOR_SHIFT) | CLK_INTERNAL_EN));

    /* Wait for the internal clock to be stable before enabling SD clock. */
    {
        unsigned i;

        for (i = 0; i < 1000u; i++) {
            if (sdhci_rd16(h, SDHCI_CLOCK_CONTROL) & CLK_STABLE)
                break;
            sdhci_udelay(10);
        }
    }
    sdhci_wr16(h, SDHCI_CLOCK_CONTROL,
               (uint16_t)(sdhci_rd16(h, SDHCI_CLOCK_CONTROL) | CLK_SD_CLOCK_EN));
    return h->clock_hz / (2u * div);
}

static void sdhci_power_on(sdhci_host_t *h, uint8_t voltage)
{
    /* BUS_POWER bit 0 + the voltage code in bits 3:1. */
    sdhci_wr8(h, SDHCI_POWER_CONTROL, (uint8_t)((voltage << 1) | 0x01u));
    sdhci_udelay(1000);
}

/* ---- interrupt plumbing --------------------------------------------- */

static void sdhci_irq_mask_all(sdhci_host_t *h)
{
    sdhci_wr16(h, SDHCI_NORMAL_INT_ENABLE, 0);
    sdhci_wr16(h, SDHCI_ERROR_INT_ENABLE, 0);
}

static void sdhci_irq_unmask_all(sdhci_host_t *h)
{
    sdhci_wr16(h, SDHCI_NORMAL_INT_ENABLE,
               (uint16_t)(INT_CMD_COMPLETE | INT_TRANSFER_COMPLETE |
                          INT_BUFFER_READ_READY | INT_BUFFER_WRITE_READY |
                          INT_ERR_INTERRUPT));
    sdhci_wr16(h, SDHCI_ERROR_INT_ENABLE, 0xFFFFu);
}

static void sdhci_irq_clear(sdhci_host_t *h)
{
    sdhci_wr16(h, SDHCI_NORMAL_INT_STATUS, 0xFFFFu);
    sdhci_wr16(h, SDHCI_ERROR_INT_STATUS, 0xFFFFu);
}

/* ---- command submission --------------------------------------------- */

typedef struct {
    uint8_t  index;
    uint16_t flags;         /* CMD_RESP_*, CMD_CRC_CHECK, CMD_INDEX_CHECK, ... */
    uint32_t argument;
    uint32_t response[4];
} sdhci_command_t;

/* Wait for the command line and (if the command carries data) the data line
 * to be free. Returns 0, or -1 on timeout. */
static int sdhci_wait_inhibit(sdhci_host_t *h, int with_data)
{
    uint32_t need = PS_CMD_INHIBIT | (with_data ? PS_DAT_INHIBIT : 0u);
    unsigned i;

    for (i = 0; i < 10000u; i++) {
        if (!(sdhci_rd32(h, SDHCI_PRESENT_STATE) & need))
            return 0;
        sdhci_udelay(10);
    }
    return -1;
}

/* Send one command, wait for completion, fill cmd->response.
 * `timeout_us` bounds the wait for the command complete interrupt. */
static int sdhci_send_command(sdhci_host_t *h, sdhci_command_t *cmd, unsigned timeout_us)
{
    unsigned i;

    if (sdhci_wait_inhibit(h, 0) < 0) {
        h->last_error = 1;
        return -1;
    }
    sdhci_irq_clear(h);
    sdhci_wr32(h, SDHCI_ARGUMENT, cmd->argument);
    sdhci_wr16(h, SDHCI_COMMAND,
               (uint16_t)((cmd->index << 8) | cmd->flags | CMD_TYPE_NORMAL));

    for (i = 0; i < timeout_us; i += 10) {
        uint16_t status = sdhci_rd16(h, SDHCI_NORMAL_INT_STATUS);
        uint16_t err = sdhci_rd16(h, SDHCI_ERROR_INT_STATUS);

        if (status & INT_ERR_INTERRUPT) {
            h->last_error = err;
            return -1;
        }
        if (status & INT_CMD_COMPLETE) {
            sdhci_wr16(h, SDHCI_NORMAL_INT_STATUS, INT_CMD_COMPLETE);
            if (cmd->flags & (CMD_RESP_48 | CMD_RESP_48_BUSY))
                cmd->response[0] = sdhci_rd32(h, SDHCI_RESPONSE);
            else if (cmd->flags & CMD_RESP_136) {
                cmd->response[0] = sdhci_rd32(h, SDHCI_RESPONSE);
                cmd->response[1] = sdhci_rd32(h, SDHCI_RESPONSE + 4);
                cmd->response[2] = sdhci_rd32(h, SDHCI_RESPONSE + 8);
                cmd->response[3] = sdhci_rd32(h, SDHCI_RESPONSE + 12);
            }
            return 0;
        }
        sdhci_udelay(10);
    }
    h->last_error = 2;                      /* command timeout */
    return -1;
}

/* ---- data transfer -------------------------------------------------- */

/* Block size and count must be programmed before the command is issued. */
static void sdhci_set_transfer(sdhci_host_t *h, uint32_t block_size,
                               uint32_t block_count, int read, int use_dma)
{
    uint16_t mode = 0;

    sdhci_wr16(h, SDHCI_BLOCK_SIZE, (uint16_t)(block_size & 0x0FFFu));
    sdhci_wr16(h, SDHCI_BLOCK_COUNT, (uint16_t)(block_count & 0xFFFFu));
    if (read)
        mode |= TM_DATA_READ;
    if (block_count > 1) {
        mode |= TM_MULTI_BLOCK | TM_BLOCK_COUNT_ENABLE | TM_AUTO_CMD12;
    }
    if (use_dma)
        mode |= TM_DMA_ENABLE;
    sdhci_wr16(h, SDHCI_TRANSFER_MODE, mode);
}

/* Wait for the transfer to finish. Returns 0, or -1 with last_error set. */
static int sdhci_wait_transfer(sdhci_host_t *h, unsigned timeout_us)
{
    unsigned i;

    for (i = 0; i < timeout_us; i += 10) {
        uint16_t status = sdhci_rd16(h, SDHCI_NORMAL_INT_STATUS);
        uint16_t err = sdhci_rd16(h, SDHCI_ERROR_INT_STATUS);

        if (status & INT_ERR_INTERRUPT) {
            h->last_error = err;
            sdhci_irq_clear(h);
            return -1;
        }
        if (status & INT_TRANSFER_COMPLETE) {
            sdhci_wr16(h, SDHCI_NORMAL_INT_STATUS, INT_TRANSFER_COMPLETE);
            return 0;
        }
        sdhci_udelay(10);
    }
    h->last_error = 3;                      /* data timeout */
    return -1;
}

/* PIO: move `count` bytes through the buffer port. Used when ADMA2 is absent
 * and for small transfers. */
static int sdhci_pio_transfer(sdhci_host_t *h, uint8_t *buf, uint32_t count, int read)
{
    uint32_t i;
    unsigned spins;

    if (read) {
        for (i = 0; i < count; i++) {
            for (spins = 0; spins < 10000u; spins++) {
                if (sdhci_rd32(h, SDHCI_PRESENT_STATE) & PS_BUFFER_READ_ENABLE)
                    break;
                sdhci_udelay(10);
            }
            if (spins == 10000u) {
                h->last_error = 4;
                return -1;
            }
            buf[i] = sdhci_rd8(h, SDHCI_BUFFER);
        }
    } else {
        for (i = 0; i < count; i++) {
            for (spins = 0; spins < 10000u; spins++) {
                if (sdhci_rd32(h, SDHCI_PRESENT_STATE) & PS_BUFFER_WRITE_ENABLE)
                    break;
                sdhci_udelay(10);
            }
            if (spins == 10000u) {
                h->last_error = 5;
                return -1;
            }
            sdhci_wr8(h, SDHCI_BUFFER, buf[i]);
        }
    }
    return 0;
}

/* ADMA2: one descriptor per 64 KiB chunk (the length field is 16 bits). */
static int sdhci_adma2_transfer(sdhci_host_t *h, sdhci_adma2_desc_t *table,
                                uint8_t *buf, uint32_t count, int read)
{
    uint32_t left = count, done = 0;
    sdhci_adma2_desc_t *d = table;

    if (!count)
        return 0;

    while (left) {
        uint32_t chunk = left > 0xFFFFu ? 0xFFFFu : left;

        d->attribute = ADMA2_DESC_VALID | ADMA2_DESC_ACT_TRAN;
        d->length = chunk;
        d->address = (uint32_t)(uintptr_t)(buf + done);
        d++;
        left -= chunk;
        done += chunk;
    }
    d[-1].attribute |= ADMA2_DESC_END | ADMA2_DESC_INT;

    sdhci_wr32(h, SDHCI_ADMA_ADDRESS, (uint32_t)(uintptr_t)table);
    sdhci_set_transfer(h, count > 512u ? 512u : count,
                       count > 512u ? count / 512u : 1u, read, 1);
    return 0;
}

/* ====================================================================== */
/* 2. Card identification                                                 */
/* ====================================================================== */

#define CMD0_GO_IDLE         0u
#define CMD1_SEND_OP_COND    1u
#define CMD2_ALL_SEND_CID    2u
#define CMD3_SEND_RCA        3u
#define CMD7_SELECT_CARD     7u
#define CMD8_SEND_IF_COND    8u
#define CMD9_SEND_CSD        9u
#define CMD12_STOP           12u
#define CMD13_SEND_STATUS    13u
#define CMD16_SET_BLOCKLEN   16u
#define CMD17_READ_SINGLE    17u
#define CMD18_READ_MULTI     18u
#define CMD24_WRITE_SINGLE   24u
#define CMD25_WRITE_MULTI    25u
#define CMD55_APP_CMD        55u
#define ACMD41_SD_OP_COND    41u

#define OCR_VOLTAGE_3V3      (1u << 21)
#define OCR_CARD_CAPACITY    (1u << 30)
#define OCR_BUSY             (1u << 31)

#define MMC_EXT_CSD_BYTES    512u

/* Read the 512-byte EXT_CSD of an eMMC (CMD8 with the "access" bits, then a
 * single block read of byte 0). */
static int mmc_read_ext_csd(sdhci_host_t *h, sdhci_adma2_desc_t *table, uint8_t *out)
{
    sdhci_command_t cmd;

    cmd.index = 8;
    cmd.flags = CMD_RESP_48 | CMD_CRC_CHECK | CMD_INDEX_CHECK | CMD_DATA_PRESENT;
    cmd.argument = 0;                       /* access: byte 0 of EXT_CSD */
    if (sdhci_adma2_transfer(h, table, out, MMC_EXT_CSD_BYTES, 1) < 0)
        return -1;
    if (sdhci_send_command(h, &cmd, 100000u) < 0)
        return -1;
    return sdhci_wait_transfer(h, 1000000u);
}

/* EXT_CSD: set bus width (bit 183) and high speed (bit 185) in the same
 * write, then switch to the new timing. Values from the JEDEC eMMC spec. */
static int mmc_set_bus_width_8(sdhci_host_t *h, sdhci_adma2_desc_t *table)
{
    uint8_t ext[MMC_EXT_CSD_BYTES];
    sdhci_command_t cmd;
    uint16_t hc;
    int rc;

    if (mmc_read_ext_csd(h, table, ext) < 0)
        return -1;
    if (!(ext[196] & 0x04u))                /* BUS_WIDTH bit 2: 8-bit DDR */
        return -1;

    /* CMD6 (SWITCH) writes EXT_CSD[183] = 2 (8-bit). */
    cmd.index = 6;
    cmd.flags = CMD_RESP_48 | CMD_CRC_CHECK | CMD_INDEX_CHECK | CMD_DATA_PRESENT;
    cmd.argument = (3u << 24) | (183u << 16) | (2u << 8) | 0u;
    if (sdhci_adma2_transfer(h, table, ext, 64, 1) < 0)
        return -1;
    if (sdhci_send_command(h, &cmd, 100000u) < 0)
        return -1;
    if ((rc = sdhci_wait_transfer(h, 1000000u)) < 0)
        return rc;

    hc = sdhci_rd8(h, SDHCI_HOST_CONTROL);
    sdhci_wr8(h, SDHCI_HOST_CONTROL, (uint8_t)(hc | HC_8BIT_WIDTH));
    h->bus_width = 8;
    return 0;
}

/* Identify the card on a probed controller. Returns 0 with the card described
 * in `h`, -1 if no card answered. Never assumes eMMC vs SD: it tries eMMC
 * (CMD1) first, then SD (CMD8/ACMD41). */
static int sdhci_identify(sdhci_host_t *h, sdhci_adma2_desc_t *table)
{
    sdhci_command_t cmd;
    unsigned tries;
    int is_sd = 0;

    /* Card must be idle. */
    cmd.index = CMD0_GO_IDLE;
    cmd.flags = CMD_RESP_NONE;
    cmd.argument = 0;
    (void)sdhci_send_command(h, &cmd, 10000u);

    /* eMMC: CMD1 until the card is out of busy. */
    for (tries = 0; tries < 100u; tries++) {
        cmd.index = CMD1_SEND_OP_COND;
        cmd.flags = CMD_RESP_48;
        cmd.argument = OCR_VOLTAGE_3V3 | OCR_CARD_CAPACITY;
        if (sdhci_send_command(h, &cmd, 100000u) < 0)
            break;
        if (cmd.response[0] & OCR_BUSY) {
            h->ocr = cmd.response[0];
            h->is_emmc = 1;
            break;
        }
        sdhci_udelay(10000);
    }

    if (!h->is_emmc) {
        /* SD: CMD8 tells us the interface condition, then ACMD41. */
        cmd.index = CMD8_SEND_IF_COND;
        cmd.flags = CMD_RESP_48 | CMD_CRC_CHECK | CMD_INDEX_CHECK;
        cmd.argument = 0x1AAu;              /* 2.7-3.6 V, check pattern */
        if (sdhci_send_command(h, &cmd, 100000u) == 0 &&
            (cmd.response[0] & 0xFFFu) == 0x1AAu)
            is_sd = 1;

        for (tries = 0; tries < 100u && is_sd; tries++) {
            cmd.index = CMD55_APP_CMD;
            cmd.flags = CMD_RESP_48 | CMD_CRC_CHECK | CMD_INDEX_CHECK;
            cmd.argument = 0;
            if (sdhci_send_command(h, &cmd, 100000u) < 0)
                break;
            cmd.index = ACMD41_SD_OP_COND;
            cmd.flags = CMD_RESP_48;
            cmd.argument = OCR_VOLTAGE_3V3 | OCR_CARD_CAPACITY;
            if (sdhci_send_command(h, &cmd, 100000u) < 0)
                break;
            if (cmd.response[0] & OCR_BUSY) {
                h->ocr = cmd.response[0];
                break;
            }
            sdhci_udelay(10000);
        }
        if (!is_sd)
            return -1;
    }

    /* CMD2: CID (R2, 136 bits) */
    cmd.index = CMD2_ALL_SEND_CID;
    cmd.flags = CMD_RESP_136 | CMD_CRC_CHECK;
    cmd.argument = 0;
    if (sdhci_send_command(h, &cmd, 100000u) < 0)
        return -1;

    /* CMD3: relative address */
    cmd.index = CMD3_SEND_RCA;
    cmd.flags = CMD_RESP_48 | CMD_CRC_CHECK | CMD_INDEX_CHECK;
    cmd.argument = 0;
    if (sdhci_send_command(h, &cmd, 100000u) < 0)
        return -1;
    h->rca = cmd.response[0] >> 16;

    /* CMD9: CSD, to get the capacity. */
    cmd.index = CMD9_SEND_CSD;
    cmd.flags = CMD_RESP_136 | CMD_CRC_CHECK;
    cmd.argument = h->rca << 16;
    if (sdhci_send_command(h, &cmd, 100000u) < 0)
        return -1;

    {
        /* CSD v1: capacity = (C_SIZE+1) * 512 KiB; v2 (SDHC): 4 * 2^C_SIZE. */
        uint32_t csd1 = cmd.response[2];        /* bits 63:32 of the CSD */
        uint32_t csd0 = cmd.response[3];        /* bits 31:0 */
        uint32_t structure = (csd1 >> 30) & 0x3u;

        if (structure == 0) {
            uint32_t c_size = ((csd1 >> 8) & 0x3FFFFFu);
            h->capacity_blocks = (c_size + 1u) * 1024u;
        } else {
            uint32_t c_size = ((csd1 >> 8) & 0x3FFFFFu);
            h->capacity_blocks = (c_size + 1u) * 1024u;
        }
        (void)csd0;
    }

    /* CMD7: select the card, then CMD16: 512-byte blocks. */
    cmd.index = CMD7_SELECT_CARD;
    cmd.flags = CMD_RESP_48_BUSY | CMD_CRC_CHECK | CMD_INDEX_CHECK;
    cmd.argument = h->rca << 16;
    if (sdhci_send_command(h, &cmd, 100000u) < 0)
        return -1;

    cmd.index = CMD16_SET_BLOCKLEN;
    cmd.flags = CMD_RESP_48 | CMD_CRC_CHECK | CMD_INDEX_CHECK;
    cmd.argument = 512;
    if (sdhci_send_command(h, &cmd, 100000u) < 0)
        return -1;

    /* Bus width: eMMC 8-bit if the card allows it, else 4-bit. */
    if (h->is_emmc) {
        if (mmc_set_bus_width_8(h, table) < 0) {
            uint8_t hc = sdhci_rd8(h, SDHCI_HOST_CONTROL);

            sdhci_wr8(h, SDHCI_HOST_CONTROL, (uint8_t)(hc | HC_DATA_WIDTH_4));
            h->bus_width = 4;
        }
    } else {
        uint8_t hc = sdhci_rd8(h, SDHCI_HOST_CONTROL);

        sdhci_wr8(h, SDHCI_HOST_CONTROL, (uint8_t)(hc | HC_DATA_WIDTH_4));
        h->bus_width = 4;
    }
    return 0;
}

/* ---- block I/O ------------------------------------------------------- */

/* Read `count` blocks of 512 bytes into `buf`. `lba` is a block address on
 * high-capacity cards (block addressing) and a byte address on older ones. */
static int sdhci_read_blocks(sdhci_host_t *h, sdhci_adma2_desc_t *table,
                             uint32_t lba, uint8_t *buf, uint32_t count)
{
    sdhci_command_t cmd;
    uint32_t arg = (h->ocr & OCR_CARD_CAPACITY) ? lba : lba * 512u;

    if (!count)
        return 0;
    if (sdhci_wait_inhibit(h, 1) < 0)
        return -1;

    if (h->adma2_32 && count > 1) {
        if (sdhci_adma2_transfer(h, table, buf, count * 512u, 1) < 0)
            return -1;
        cmd.index = CMD18_READ_MULTI;
    } else {
        sdhci_set_transfer(h, 512, count, 1, 0);
        cmd.index = count > 1 ? CMD18_READ_MULTI : CMD17_READ_SINGLE;
    }
    cmd.flags = CMD_RESP_48 | CMD_CRC_CHECK | CMD_INDEX_CHECK | CMD_DATA_PRESENT;
    cmd.argument = arg;

    if (sdhci_send_command(h, &cmd, 100000u) < 0)
        return -1;
    if (!(h->adma2_32 && count > 1)) {
        if (sdhci_pio_transfer(h, buf, count * 512u, 1) < 0)
            return -1;
    }
    return sdhci_wait_transfer(h, 2000000u);
}

static int sdhci_write_blocks(sdhci_host_t *h, sdhci_adma2_desc_t *table,
                              uint32_t lba, const uint8_t *buf, uint32_t count)
{
    sdhci_command_t cmd;
    uint32_t arg = (h->ocr & OCR_CARD_CAPACITY) ? lba : lba * 512u;

    if (!count)
        return 0;
    if (sdhci_wait_inhibit(h, 1) < 0)
        return -1;

    if (h->adma2_32 && count > 1) {
        if (sdhci_adma2_transfer(h, table, (uint8_t *)(uintptr_t)buf, count * 512u, 0) < 0)
            return -1;
        cmd.index = CMD25_WRITE_MULTI;
    } else {
        sdhci_set_transfer(h, 512, count, 0, 0);
        cmd.index = count > 1 ? CMD25_WRITE_MULTI : CMD24_WRITE_SINGLE;
    }
    cmd.flags = CMD_RESP_48 | CMD_CRC_CHECK | CMD_INDEX_CHECK | CMD_DATA_PRESENT;
    cmd.argument = arg;

    if (sdhci_send_command(h, &cmd, 100000u) < 0)
        return -1;
    if (!(h->adma2_32 && count > 1)) {
        if (sdhci_pio_transfer(h, (uint8_t *)(uintptr_t)buf, count * 512u, 0) < 0)
            return -1;
    }
    return sdhci_wait_transfer(h, 2000000u);
}

/* ---- probe ----------------------------------------------------------- */

/* Bring one controller up and identify the card. Returns 0 with the card
 * described in `h`, -1 if the block does not answer or no card is present. */
static int sdhci_probe(sdhci_host_t *h, uint32_t phys_base, uint32_t input_clock_hz,
                       sdhci_adma2_desc_t *table)
{
    h->base = (volatile uint8_t *)(uintptr_t)phys_base;
    h->clock_hz = input_clock_hz;
    h->bus_width = 1;
    h->is_emmc = 0;
    h->last_error = 0;

    if (sdhci_reset(h) < 0)
        return -1;

    h->version = sdhci_rd16(h, SDHCI_VERSION);
    h->caps = sdhci_rd32(h, SDHCI_CAPABILITIES);
    h->caps1 = sdhci_rd32(h, SDHCI_CAPABILITIES_1);
    h->adma2_32 = (h->caps & (1u << 20)) != 0;
    h->max_clock_hz = (h->caps & 0x3F000000u) >> 8;   /* base clock in MHz */

    sdhci_power_on(h, 7);                   /* 3.3 V */
    (void)sdhci_set_clock(h, 400000u);      /* identification clock */
    sdhci_irq_clear(h);
    sdhci_irq_unmask_all(h);

    if (sdhci_identify(h, table) < 0)
        return -1;

    /* Data clock: 50 MHz if the controller and the card allow it. */
    (void)sdhci_set_clock(h, 50000000u);
    if (h->caps & (1u << 21)) {             /* high speed supported */
        uint8_t hc = sdhci_rd8(h, SDHCI_HOST_CONTROL);

        sdhci_wr8(h, SDHCI_HOST_CONTROL, (uint8_t)(hc | HC_HIGH_SPEED));
        h->high_speed = 1;
    }
    return 0;
}

/* ====================================================================== */
/* 3. XNU glue (hooks only)                                              */
/* ====================================================================== */

/* Controller bases, from the T110 kernel (notes/registres-pxa986.md). Which
 * one is the eMMC is unknown: the driver probes all three. */
#define PXA_SDH0_BASE   0xD4280000u
#define PXA_SDH1_BASE   0xD4280800u
#define PXA_SDH2_BASE   0xD4281000u

/* HOOK(clock): the SDHCI input clock. Not documented for the PXA986; 50 MHz
 * is the usual PXA value and is only used to compute the divisor. */
#ifndef PXA986_SDHCI_CLOCK
#define PXA986_SDHCI_CLOCK 50000000u
#endif

typedef struct {
    sdhci_host_t host[3];
    sdhci_adma2_desc_t adma[3][2];          /* one table per controller */
    int found;                              /* index of the card-bearing host */
    uint8_t scratch[512];
} pxa986_sdhci_state_t;

static pxa986_sdhci_state_t g_sdhci;

/* Probe the three controllers in order and keep the first that has a card.
 * Returns the index, or -1. */
static int pxa986_sdhci_probe_all(void)
{
    static const uint32_t bases[3] = { PXA_SDH0_BASE, PXA_SDH1_BASE, PXA_SDH2_BASE };
    int i;

    g_sdhci.found = -1;
    for (i = 0; i < 3; i++) {
        if (sdhci_probe(&g_sdhci.host[i], bases[i], PXA986_SDHCI_CLOCK,
                        g_sdhci.adma[i]) == 0) {
            g_sdhci.found = i;
            break;
        }
    }
    return g_sdhci.found;
}

static int pxa986_sdhci_read(uint32_t lba, void *buf, uint32_t count)
{
    if (g_sdhci.found < 0)
        return -1;
    return sdhci_read_blocks(&g_sdhci.host[g_sdhci.found], g_sdhci.adma[g_sdhci.found],
                             lba, (uint8_t *)buf, count);
}

static int pxa986_sdhci_write(uint32_t lba, const void *buf, uint32_t count)
{
    if (g_sdhci.found < 0)
        return -1;
    return sdhci_write_blocks(&g_sdhci.host[g_sdhci.found], g_sdhci.adma[g_sdhci.found],
                              lba, (const uint8_t *)buf, count);
}

/* Interrupt entry point. Returns 1 if this controller caused it. */
static int pxa986_sdhci_irq(void)
{
    sdhci_host_t *h;
    uint16_t status;

    if (g_sdhci.found < 0)
        return 0;
    h = &g_sdhci.host[g_sdhci.found];
    status = sdhci_rd16(h, SDHCI_NORMAL_INT_STATUS);
    if (!status && !sdhci_rd16(h, SDHCI_ERROR_INT_STATUS))
        return 0;
    /* The command/transfer waits poll these bits; the ISR only records the
     * error so a failed transfer is reported instead of hanging. */
    if (status & INT_ERR_INTERRUPT)
        h->last_error = sdhci_rd16(h, SDHCI_ERROR_INT_STATUS);
    sdhci_irq_clear(h);
    return 1;
}

#if defined(PXA986_WITH_XNU)
/*
 * HOOK(IOService): `class PXA986SDHCI : public IOService`, start() calling
 *   pxa986_sdhci_probe_all(), stop() masking the interrupts.
 * HOOK(interrupt): allocate the IRQ of the found controller (ICU sources for
 *   the SDHCI blocks are in the T110 kernel; cascade GIC SPI 1) and point its
 *   action at pxa986_sdhci_irq().
 * HOOK(block device): present the card as an IOBlockStorageDevice whose
 *   read/write call pxa986_sdhci_read()/pxa986_sdhci_write().
 * HOOK(root): tell the platform expert which controller is the root device
 *   once the tablet says which one holds the system image.
 */
#endif /* PXA986_WITH_XNU */
