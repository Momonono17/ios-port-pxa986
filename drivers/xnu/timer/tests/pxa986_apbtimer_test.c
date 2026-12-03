#include <stdio.h>
#include <string.h>
#include "../pxa986_apbtimer.h"

static uint32_t regs[0x100], apbc, now;
static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

static void tick(void *a) { (void)a; now += 7; }
/* fake: reads of CVWR(2) return `now` once latched; CR(1) returns now>>7 */
static void sync(void) { regs[0xA4/4 + 2] = now; regs[0x28/4 + 1] = now >> 7; }

/* wrap accessors via hook: update before each use */
static void hook(void *a) { tick(a); sync(); }

int main(void)
{
    apbtmr_t t = { regs, &apbc, hook, 0 };
    memset(regs, 0, sizeof regs);

    CHECK(apbtmr_init(&t) == 0);
    CHECK(apbc == (APBC_APBCLK | APBC_FNCLK | APBC_FNCLKSEL(3)));
    CHECK(regs[TMR_CCR/4] == (TMR_CCR_CS_0(1) | TMR_CCR_CS_1(1)));
    CHECK(regs[TMR_CER/4] == 0x6);
    CHECK(regs[TMR_CMR/4] == 0x6);
    CHECK(regs[TMR_PLCR(0)/4] == 1);

    /* register map sanity vs kernel macros */
    CHECK(TMR_TN_MM(0,0) == 0x04 && TMR_CR(1) == 0x2C && TMR_SR(0) == 0x34);
    CHECK(TMR_IER(0) == 0x40 && TMR_ICR(0) == 0x74 && TMR_CVWR(2) == 0xAC);

    uint32_t b = now;
    apbtmr_delay_us(&t, 1000);
    CHECK((uint32_t)(now - b) >= 3250);

    /* wraparound */
    now = 0xFFFFFF00u; sync();
    b = now;
    apbtmr_delay_us(&t, 1000);
    CHECK((uint32_t)(now - b) >= 3250 && (uint32_t)(now - b) < 3300);

    apbtmr_oneshot(&t, 100);
    CHECK(regs[TMR_TN_MM(0,0)/4] == 99);
    CHECK(regs[TMR_CER/4] == 0x7 && regs[TMR_IER(0)/4] == 1);
    CHECK(regs[TMR_CCR/4] == (TMR_CCR_CS_0(1) | TMR_CCR_CS_1(1)));
    apbtmr_irq_ack(&t);
    CHECK(regs[TMR_CER/4] == 0x6);
    apbtmr_stop(&t);
    CHECK(regs[TMR_IER(0)/4] == 0);

    /* frozen counter detected */
    apbtmr_t f = { regs, &apbc, 0, 0 };
    CHECK(apbtmr_init(&f) == -1);

    printf(fails ? "%d FAILED\n" : "all apbtimer checks passed\n", fails);
    return fails != 0;
}
