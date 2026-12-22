#include "pxa986_apbtimer.h"

#define R(t,off) ((t)->base[(off) >> 2])
#define TIMER2_EN 0x4u

static void hook(apbtmr_t *t) { if (t->poll_hook) t->poll_hook(t->hook_arg); }

int apbtmr_init(apbtmr_t *t)
{
    *t->apbc = APBC_APBCLK | APBC_RST;
    *t->apbc = APBC_APBCLK | APBC_FNCLK | APBC_FNCLKSEL(3);

    R(t, TMR_CER) = 0;
    R(t, TMR_CCR) = TMR_CCR_CS_0(1) | TMR_CCR_CS_1(1);
    R(t, TMR_CMR) = 0x2u | TIMER2_EN;
    R(t, TMR_PLCR(0)) = 1;
    R(t, TMR_PLCR(1)) = 0;
    R(t, TMR_PLCR(2)) = 0;
    for (unsigned n = 0; n < 3; n++) {
        R(t, TMR_ICR(n)) = 0x7;
        R(t, TMR_IER(n)) = 0;
    }
    R(t, TMR_CER) = 0x2u | TIMER2_EN;

    uint32_t a = apbtmr_now_fast(t);
    for (unsigned i = 0; i < 1000; i++) {
        hook(t);
        if (apbtmr_now_fast(t) != a) return 0;
    }
    return -1;
}

uint32_t apbtmr_now_fast(apbtmr_t *t)
{
    R(t, TMR_CVWR(2)) = 1;           /* latch */
    hook(t);                         /* host tests: fake counter updates here */
    (void)R(t, TMR_CVWR(2));
    (void)R(t, TMR_CVWR(2));
    return R(t, TMR_CVWR(2));
}

uint32_t apbtmr_now_slow(apbtmr_t *t)
{
    uint32_t a = R(t, TMR_CR(1)), b = R(t, TMR_CR(1));
    while (a != b) { a = b; b = R(t, TMR_CR(1)); }
    return b;
}

void apbtmr_delay_us(apbtmr_t *t, uint32_t us)
{
    /* ticks = us * 13 / 4, shift instead of divide */
    uint32_t ticks = (uint32_t)(((uint64_t)us * 13u) >> 2);
    uint32_t begin = apbtmr_now_fast(t);
    while ((uint32_t)(apbtmr_now_fast(t) - begin) < ticks)
        ;
}

void apbtmr_oneshot(apbtmr_t *t, uint32_t delta)
{
    R(t, TMR_CER) = 0x2u | TIMER2_EN;
    R(t, TMR_CCR) = TMR_CCR_CS_0(0) | TMR_CCR_CS_1(1);  /* kernel workaround */
    R(t, TMR_ICR(0)) = 1;
    R(t, TMR_IER(0)) = 1;
    R(t, TMR_TN_MM(0, 0)) = delta - 1;
    R(t, TMR_CCR) = TMR_CCR_CS_0(1) | TMR_CCR_CS_1(1);
    R(t, TMR_CER) = 0x3u | TIMER2_EN;
}

int apbtmr_irq_pending(apbtmr_t *t) { return R(t, TMR_SR(0)) & 1u; }

void apbtmr_irq_ack(apbtmr_t *t)
{
    R(t, TMR_ICR(0)) = 1;
    R(t, TMR_CER) = 0x2u | TIMER2_EN;
}

void apbtmr_stop(apbtmr_t *t)
{
    R(t, TMR_IER(0)) = 0;
    R(t, TMR_CER) = 0x2u | TIMER2_EN;
}
