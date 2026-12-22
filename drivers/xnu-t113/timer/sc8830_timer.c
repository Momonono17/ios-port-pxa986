/* Spreadtrum SC8830 AP Timer driver for XNU (SM-T113 goyavewifi). */
#include "sc8830_timer.h"

static inline volatile uint32_t *reg_ptr(uintptr_t base, uint32_t off)
{
    return (volatile uint32_t *)(base + off);
}

void sc8830_timer_init(uintptr_t base, uint32_t load_val, int periodic)
{
    uint32_t ctl = TIMER_CTL_ENABLE | (periodic ? TIMER_CTL_MODE_PERIODIC : 0u);
    *reg_ptr(base, TIMER_CTL) = 0u;
    *reg_ptr(base, TIMER_LOAD) = load_val;
    *reg_ptr(base, TIMER_INT) = 0x1u; /* enable + clear */
    *reg_ptr(base, TIMER_CTL) = ctl;
}

uint32_t sc8830_timer_read(uintptr_t base)
{
    return *reg_ptr(base, TIMER_VALUE);
}

void sc8830_timer_ack_irq(uintptr_t base)
{
    *reg_ptr(base, TIMER_INT) |= (1u << 3);
}
