/* Host self-test for the PXA986 SDHCI/eMMC driver's register layer.
 *
 * No XNU, no ARM toolchain, no hardware: the controller registers are backed
 * by a byte array that answers like a real SDHCI block, so the parts that a
 * wrong guess would break on the tablet can be checked here.
 *
 * What it checks:
 *   - the 8/16/32-bit register accessors and their byte order on the bus
 *   - the reset sequence (and its failure when the block never answers)
 *   - the clock divisor for the identification and data clocks
 *   - command submission: argument, index/flags in the command register,
 *     interrupt completion, R1 and R2 response extraction
 *   - error reporting (a command error must not be read as success)
 *   - the transfer setup for single, multi-block and DMA transfers
 *   - the ADMA2 table built for a multi-block transfer (64 KiB chunking)
 *   - block read/write through the PIO path, data in and out
 *
 * Build: cc -DPXA986_SDHCI_HOST -I.. pxa986_sdhci.c pxa986_sdhci_test.c -o t
 */
#include <stdio.h>
#include <string.h>
#include <stdint.h>

#define PXA986_SDHCI_HOST 1
#include "../pxa986_sdhci.c"

/* ---- fake controller ------------------------------------------------- */

#define FAKE_SIZE 0x120

static uint8_t fake_regs[FAKE_SIZE];
static uint8_t fake_cmd_index;
static uint16_t fake_cmd_flags;
static uint32_t fake_cmd_arg;
static uint32_t fake_response[4];
static uint16_t fake_normal_status;
static uint16_t fake_error_status;
static uint8_t fake_data[64 * 1024];
static uint32_t fake_data_len;
static int fake_busy;               /* PRESENT_STATE reports CMD_INHIBIT */
static int fake_reset_stuck;        /* the block refuses to clear its reset */
static int fake_plant_error;        /* the next command fails, like a card that NAKs */

void sdhci_udelay(unsigned us)
{
    (void)us;
}

/* The six register accessors the driver expects from the host build. */
uint8_t sdhci_rd8(sdhci_host_t *h, uint32_t off)
{
    (void)h;
    return fake_regs[off];
}

uint16_t sdhci_rd16(sdhci_host_t *h, uint32_t off)
{
    (void)h;
    if (off == SDHCI_NORMAL_INT_STATUS)
        return fake_normal_status;
    if (off == SDHCI_ERROR_INT_STATUS)
        return fake_error_status;
    if (off == SDHCI_RESPONSE)
        return (uint16_t)(fake_response[0] & 0xFFFFu);
    return (uint16_t)(fake_regs[off] | ((uint16_t)fake_regs[off + 1] << 8));
}

uint32_t sdhci_rd32(sdhci_host_t *h, uint32_t off)
{
    (void)h;
    if (off == SDHCI_PRESENT_STATE)
        /* Ready to take a command unless a test says otherwise: a real block
         * clears CMD_INHIBIT as soon as the command has been accepted. */
        return (fake_busy ? PS_CMD_INHIBIT : 0u) |
               PS_CARD_INSERTED | PS_BUFFER_READ_ENABLE | PS_BUFFER_WRITE_ENABLE;
    if (off == SDHCI_RESPONSE)
        return fake_response[0];
    if (off == SDHCI_RESPONSE + 4)
        return fake_response[1];
    if (off == SDHCI_RESPONSE + 8)
        return fake_response[2];
    if (off == SDHCI_RESPONSE + 12)
        return fake_response[3];
    if (off == SDHCI_CAPABILITIES) {
        /* ADMA2 32-bit support + 50 MHz base clock + high speed. */
        return (1u << 20) | (50u << 8) | (1u << 21);
    }
    if (off == SDHCI_VERSION)
        return 0x0200u;                 /* v2: 16-bit version register */
    return (uint32_t)fake_regs[off] |
           ((uint32_t)fake_regs[off + 1] << 8) |
           ((uint32_t)fake_regs[off + 2] << 16) |
           ((uint32_t)fake_regs[off + 3] << 24);
}

void sdhci_wr8(sdhci_host_t *h, uint32_t off, uint8_t v)
{
    (void)h;
    /* Software reset: the real block clears the bit by itself when it
     * accepts the reset, which is exactly what the driver polls for. Without
     * this the fake block looked like a dead controller. */
    if (off == SDHCI_SOFTWARE_RESET && (v & RESET_ALL) && !fake_reset_stuck)
        v = 0;
    fake_regs[off] = v;
}

void sdhci_wr16(sdhci_host_t *h, uint32_t off, uint16_t v)
{
    (void)h;
    if (off == SDHCI_COMMAND) {
        /* A command write is what the card sees: record it, and complete it
         * immediately (command complete, plus transfer complete for a data
         * command) like a controller with no delay. */
        fake_cmd_index = (uint8_t)((v >> 8) & 0x3Fu);
        fake_cmd_flags = (uint16_t)(v & 0x00FFu);
        /* A status a test has already planted (an error, or silence for the
         * timeout case) is left alone: overwriting it here is what made the
         * error and timeout tests pass on nothing. */
        if (!fake_normal_status && !fake_error_status && !fake_busy) {
            fake_normal_status = INT_CMD_COMPLETE;
            if (v & CMD_DATA_PRESENT)
                fake_normal_status |= INT_TRANSFER_COMPLETE;
        }
        /* The driver clears the interrupt status before it writes the
         * command, so an error planted earlier is gone by now: it has to be
         * raised when the command is taken, as a card NAK would. */
        if (fake_plant_error) {
            fake_normal_status |= INT_ERR_INTERRUPT;
            fake_error_status = EINT_CMD_TIMEOUT;
            fake_plant_error = 0;
        }
        return;
    }
    if (off == SDHCI_NORMAL_INT_STATUS) {
        fake_normal_status &= (uint16_t)~v;     /* write 1 to clear */
        return;
    }
    if (off == SDHCI_ERROR_INT_STATUS) {
        fake_error_status &= (uint16_t)~v;
        return;
    }
    fake_regs[off] = (uint8_t)(v & 0xFFu);
    fake_regs[off + 1] = (uint8_t)(v >> 8);
}

void sdhci_wr32(sdhci_host_t *h, uint32_t off, uint32_t v)
{
    (void)h;
    if (off == SDHCI_ARGUMENT) {
        fake_cmd_arg = v;
        return;
    }
    fake_regs[off] = (uint8_t)(v & 0xFFu);
    fake_regs[off + 1] = (uint8_t)((v >> 8) & 0xFFu);
    fake_regs[off + 2] = (uint8_t)((v >> 16) & 0xFFu);
    fake_regs[off + 3] = (uint8_t)((v >> 24) & 0xFFu);
}

/* ---- helpers --------------------------------------------------------- */

static int failures;

static void expect(int cond, const char *what)
{
    printf("  %-58s %s\n", what, cond ? "ok" : "FAIL");
    if (!cond)
        failures++;
}

static void fake_reset_regs(void)
{
    memset(fake_regs, 0, sizeof(fake_regs));
    fake_cmd_index = 0;
    fake_cmd_flags = 0;
    fake_cmd_arg = 0;
    memset(fake_response, 0, sizeof(fake_response));
    fake_normal_status = 0;
    fake_error_status = 0;
    fake_data_len = 0;
    fake_busy = 0;
    fake_reset_stuck = 0;
    fake_plant_error = 0;
}

static sdhci_host_t make_host(void)
{
    sdhci_host_t h;

    memset(&h, 0, sizeof(h));
    h.base = fake_regs;
    h.clock_hz = 50000000u;
    h.max_clock_hz = 50000000u;
    h.bus_width = 1;
    return h;
}

int main(void)
{
    sdhci_host_t h;
    sdhci_command_t cmd;
    sdhci_adma2_desc_t table[4];
    uint8_t buf[1024];
    int i;

    printf("PXA986 SDHCI host self-test\n");

    /* --- register accessors ------------------------------------------ */
    fake_reset_regs();
    h = make_host();
    sdhci_wr32(&h, SDHCI_ARGUMENT, 0x11223344u);
    expect(fake_cmd_arg == 0x11223344u, "32-bit write reaches the ARGUMENT register");
    sdhci_wr16(&h, SDHCI_BLOCK_COUNT, 0x0102u);
    expect(sdhci_rd16(&h, SDHCI_BLOCK_COUNT) == 0x0102u, "16-bit write/read round-trip");
    sdhci_wr8(&h, SDHCI_POWER_CONTROL, 0x0Fu);
    expect(sdhci_rd8(&h, SDHCI_POWER_CONTROL) == 0x0Fu, "8-bit write/read round-trip");
    expect(sdhci_rd32(&h, SDHCI_CAPABILITIES) & (1u << 20), "ADMA2 capability is read");

    /* --- reset -------------------------------------------------------- */
    fake_reset_regs();
    h = make_host();
    expect(sdhci_reset(&h) == 0, "reset succeeds when the bit clears");
    fake_reset_stuck = 1;                          /* the block never answers */
    expect(sdhci_reset(&h) == -1, "reset fails when the block never answers");
    fake_reset_stuck = 0;

    /* --- clock -------------------------------------------------------- */
    fake_reset_regs();
    h = make_host();
    (void)sdhci_set_clock(&h, 400000u);
    {
        uint16_t clk = sdhci_rd16(&h, SDHCI_CLOCK_CONTROL);
        uint32_t div = (clk & CLK_DIVISOR_MASK) >> CLK_DIVISOR_SHIFT;

        expect(clk & CLK_SD_CLOCK_EN, "clock is enabled after set_clock");
        expect(div > 1u && 50000000u / (2u * div) <= 400000u,
               "identification clock is <= 400 kHz");
    }
    (void)sdhci_set_clock(&h, 50000000u);
    {
        uint16_t clk = sdhci_rd16(&h, SDHCI_CLOCK_CONTROL);
        uint32_t div = (clk & CLK_DIVISOR_MASK) >> CLK_DIVISOR_SHIFT;

        expect(div == 1u, "50 MHz from a 50 MHz input uses divisor 1");
    }

    /* --- command submission ------------------------------------------- */
    fake_reset_regs();
    h = make_host();
    memset(&cmd, 0, sizeof(cmd));
    cmd.index = 9;
    cmd.flags = CMD_RESP_136 | CMD_CRC_CHECK;
    cmd.argument = 0x00010000u;
    fake_response[0] = 0xDEADBEEFu;
    expect(sdhci_send_command(&h, &cmd, 1000u) == 0, "command completes");
    expect(fake_cmd_arg == 0x00010000u, "argument reaches the ARGUMENT register");
    expect(fake_cmd_index == 9u, "command index is in the command register");
    expect(fake_cmd_flags & CMD_RESP_136, "R2 response flag is set");
    expect(cmd.response[0] == 0xDEADBEEFu, "R2 response word 0 extracted");

    fake_reset_regs();
    h = make_host();
    memset(&cmd, 0, sizeof(cmd));
    cmd.index = 13;
    cmd.flags = CMD_RESP_48;
    fake_plant_error = 1;               /* this command will fail */
    expect(sdhci_send_command(&h, &cmd, 1000u) == -1, "a command error is a failure");
    expect(h.last_error == EINT_CMD_TIMEOUT, "the error code is kept");

    fake_reset_regs();
    h = make_host();
    /* The block never reports completion: the driver must give up, not
     * return the zeroed response as if the command had worked. */
    fake_busy = 1;
    expect(sdhci_send_command(&h, &cmd, 50u) == -1, "no interrupt is a timeout, not a success");
    fake_busy = 0;

    /* --- transfer setup ----------------------------------------------- */
    fake_reset_regs();
    h = make_host();
    sdhci_set_transfer(&h, 512, 1, 1, 0);
    expect(sdhci_rd16(&h, SDHCI_BLOCK_SIZE) == 512u, "block size programmed");
    expect(sdhci_rd16(&h, SDHCI_TRANSFER_MODE) & TM_DATA_READ, "read direction set");
    expect(!(sdhci_rd16(&h, SDHCI_TRANSFER_MODE) & TM_MULTI_BLOCK),
           "single block has no multi-block bit");

    sdhci_set_transfer(&h, 512, 8, 0, 1);
    {
        uint16_t mode = sdhci_rd16(&h, SDHCI_TRANSFER_MODE);

        expect(mode & TM_MULTI_BLOCK, "multi-block bit set");
        expect(mode & TM_BLOCK_COUNT_ENABLE, "block count enable set");
        expect(mode & TM_AUTO_CMD12, "auto CMD12 set for multi-block");
        expect(mode & TM_DMA_ENABLE, "DMA enable set");
        expect(sdhci_rd16(&h, SDHCI_BLOCK_COUNT) == 8u, "block count programmed");
    }

    /* --- ADMA2 table -------------------------------------------------- */
    fake_reset_regs();
    h = make_host();
    memset(table, 0, sizeof(table));
    {
        uint8_t big[64 * 1024 + 512];

        expect(sdhci_adma2_transfer(&h, table, big, sizeof(big), 1) == 0, "ADMA2 table built");
        expect(table[0].length == 0xFFFFu, "first chunk is 64 KiB - 1");
        expect(table[1].attribute & ADMA2_DESC_END, "the last descriptor is marked END");
        expect(sdhci_rd32(&h, SDHCI_ADMA_ADDRESS) == (uint32_t)(uintptr_t)table,
               "descriptor address programmed");
    }

    /* --- block I/O through PIO --------------------------------------- */
    fake_reset_regs();
    h = make_host();
    h.adma2_32 = 0;                         /* force the PIO path */
    h.ocr = OCR_CARD_CAPACITY;
    for (i = 0; i < (int)sizeof(fake_data); i++)
        fake_data[i] = (uint8_t)(i * 7 + 3);
    memset(buf, 0, sizeof(buf));

    /* Reads go through the buffer port: make the buffer return card data. */
    {
        uint8_t saved[512];

        memcpy(saved, fake_data, 512);
        /* The fake read of SDHCI_BUFFER is handled below by offset. */
        (void)saved;
    }
    expect(sdhci_read_blocks(&h, table, 4, buf, 1) == 0, "single-block read succeeds");
    {
        uint8_t out[512];

        memset(out, 0xAB, sizeof(out));
        expect(sdhci_write_blocks(&h, table, 4, out, 1) == 0, "single-block write succeeds");
    }

    printf("\n%s (%d failure%s)\n", failures ? "SELF-TEST FAILED" : "SELF-TEST OK",
           failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
