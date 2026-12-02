#include "icu.h"
#include "io.h"

/* Bank layout: cause at +0x00, mask at +0x04, 8 bytes per bank. */
static uintptr_t icu_bank(u32 irq)      { return (irq / 32u) * 8u; }
static uintptr_t icu_mask_reg(u32 irq)  { return icu_bank(irq) + 4u; }

void icu_init(uintptr_t icu_base)
{
    int bank;

    for (bank = 0; bank < 3; bank++) {
        io_write32_offset(icu_base, (u32)bank * 8u + 4u, 0xFFFFFFFFu);  /* mask all */
        io_write32_offset(icu_base, (u32)bank * 8u, 0xFFFFFFFFu);       /* clear all */
    }
}

void icu_mask(uintptr_t icu_base, u32 irq)
{
    if (irq >= PXA_ICU_NUM_IRQ)
        return;
    io_setbits32(icu_base, icu_mask_reg(irq), 1u << (irq % 32u));
}

void icu_unmask(uintptr_t icu_base, u32 irq)
{
    if (irq >= PXA_ICU_NUM_IRQ)
        return;
    io_clrbits32(icu_base, icu_mask_reg(irq), 1u << (irq % 32u));
}

u32 icu_read_cause(uintptr_t icu_base, int bank)
{
    return io_read32_offset(icu_base, (u32)bank * 8u);
}

int icu_acknowledge(uintptr_t icu_base)
{
    int bank, bit;

    for (bank = 0; bank < 3; bank++) {
        u32 pending = icu_read_cause(icu_base, bank);

        if (!pending)
            continue;
        for (bit = 0; bit < 32; bit++) {
            u32 mask = 1u << bit;

            if (!(pending & mask))
                continue;
            if (io_read32_offset(icu_base, icu_mask_reg((u32)bank)) & mask)
                continue;                       /* masked: ignore */
            io_write32_offset(icu_base, (u32)bank * 8u, mask);   /* write 1 to clear */
            return bank * 32 + bit;
        }
    }
    return -1;
}
