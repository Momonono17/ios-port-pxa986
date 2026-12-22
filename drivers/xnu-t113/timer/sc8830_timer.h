#ifndef SC8830_TIMER_H
#define SC8830_TIMER_H

#include <stdint.h>

#define SC8830_APTIMER0_BASE    0x40220000u
#define SC8830_SYSCNT_BASE      0x40230000u
#define SC8830_ARCH_TIMER_HZ    26000000u

#define TIMER_LOAD              0x00u
#define TIMER_VALUE             0x04u
#define TIMER_CTL               0x08u
#define TIMER_INT               0x0Cu

#define TIMER_CTL_ENABLE        (1u << 7)
#define TIMER_CTL_MODE_PERIODIC (1u << 6)

void sc8830_timer_init(uintptr_t base, uint32_t load_val, int periodic);
uint32_t sc8830_timer_read(uintptr_t base);
void sc8830_timer_ack_irq(uintptr_t base);

#endif
