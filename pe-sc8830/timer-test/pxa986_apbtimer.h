/* PXA986 (PXA988 family) APB timer block.
 *
 * Register layer only. Offsets and sequences copied from the T110 kernel
 * (arch/arm/mach-mmp/time.c, include/mach/regs-timers.h, regs-apbc.h).
 * Goya config: timers 0/1 on 32768 Hz, timer 2 on the fast clock (3.25 MHz).
 *
 * Verification status: host-tested only. Not run on the tablet.
 * No runtime division (Cortex-A9 has no hardware divide).
 */
#ifndef PXA986_APBTIMER_H
#define PXA986_APBTIMER_H

#include <stdint.h>

#define PXA986_TIMER_BASE   0xD4014000u
#define PXA986_APBC_TIMERS  0xD4015034u

#define TMR_CCR        0x00u
#define TMR_TN_MM(n,m) (0x04u + ((n) << 3) + (((n) + (m)) << 2))
#define TMR_CR(n)      (0x28u + 4u * (n))
#define TMR_SR(n)      (0x34u + 4u * (n))
#define TMR_IER(n)     (0x40u + 4u * (n))
#define TMR_PLVR(n)    (0x4Cu + 4u * (n))
#define TMR_PLCR(n)    (0x58u + 4u * (n))
#define TMR_ICR(n)     (0x74u + 4u * (n))
#define TMR_CER        0x84u
#define TMR_CMR        0x88u
#define TMR_ILR(n)     (0x8Cu + 4u * (n))
#define TMR_CVWR(n)    (0xA4u + 4u * (n))

#define TMR_CCR_CS_0(x) (((x) & 3u) << 0)
#define TMR_CCR_CS_1(x) (((x) & 3u) << 2)
#define TMR_CCR_CS_2(x) (((x) & 3u) << 5)

#define APBC_APBCLK     (1u << 0)
#define APBC_FNCLK      (1u << 1)
#define APBC_RST        (1u << 2)
#define APBC_FNCLKSEL(x) (((x) & 0xFu) << 4)

#define APBTMR_FAST_HZ  3250000u
#define APBTMR_SLOW_HZ  32768u
#define APBTMR_IRQ_TIMER0  (32 + 13)   /* IRQ_PXA988_AP_TIMER1 */

typedef struct {
    volatile uint32_t *base;     /* timer block */
    volatile uint32_t *apbc;     /* APBC timers clock reg */
    void (*poll_hook)(void *);   /* host tests: advance the fake clock */
    void *hook_arg;
} apbtmr_t;

int      apbtmr_init(apbtmr_t *t);                 /* 0 ok, -1 counter frozen */
uint32_t apbtmr_now_fast(apbtmr_t *t);             /* ticks @3.25 MHz */
uint32_t apbtmr_now_slow(apbtmr_t *t);             /* ticks @32768 Hz */
void     apbtmr_delay_us(apbtmr_t *t, uint32_t us);/* us <= ~330e6 */
void     apbtmr_oneshot(apbtmr_t *t, uint32_t delta_slow_ticks);
int      apbtmr_irq_pending(apbtmr_t *t);
void     apbtmr_irq_ack(apbtmr_t *t);
void     apbtmr_stop(apbtmr_t *t);

#endif
