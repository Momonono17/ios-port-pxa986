/* MMIO accessors. Every access goes through one of these, so the PE can be
 * built either with identity mapping (early boot) or through a device window
 * later without touching the drivers. */
#ifndef PXA986_IO_H
#define PXA986_IO_H

#include "types.h"

/* Device window: physical address = virtual address in the PE's mapping. */
static inline u32 io_read32(uintptr_t phys)
{
    return *(volatile u32 *)phys;
}

static inline void io_write32(uintptr_t phys, u32 value)
{
    *(volatile u32 *)phys = value;
}

static inline u32 io_read32_offset(uintptr_t base, u32 offset)
{
    return io_read32(base + offset);
}

static inline void io_write32_offset(uintptr_t base, u32 offset, u32 value)
{
    io_write32(base + offset, value);
}

/* Read-modify-write on a 32-bit register. */
static inline void io_setbits32(uintptr_t base, u32 offset, u32 mask)
{
    io_write32_offset(base, offset, io_read32_offset(base, offset) | mask);
}

static inline void io_clrbits32(uintptr_t base, u32 offset, u32 mask)
{
    io_write32_offset(base, offset, io_read32_offset(base, offset) & ~mask);
}

/* Wait for (reg & mask) == mask, up to `loops` polls. Returns 0 on timeout. */
int io_poll_set32(uintptr_t base, u32 offset, u32 mask, u32 loops);
int io_poll_clr32(uintptr_t base, u32 offset, u32 mask, u32 loops);

#endif
