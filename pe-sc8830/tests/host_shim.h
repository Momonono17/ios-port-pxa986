/* Point the register helpers at the host's fake peripheral base. */
#ifndef PXA986_HOST_SHIM_H
#define PXA986_HOST_SHIM_H
#include <stdint.h>

uint32_t host_readl(uintptr_t addr);
void host_writel(uint32_t v, uintptr_t addr);

#ifdef PXA986_TIMER_HOST
#define readl(a)        host_readl((uintptr_t)(a))
#define writel(v, a)    host_writel((uint32_t)(v), (uintptr_t)(a))
#endif

#endif
