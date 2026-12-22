#include "io.h"

int io_poll_set32(uintptr_t base, u32 offset, u32 mask, u32 loops)
{
    while (loops--) {
        if ((io_read32_offset(base, offset) & mask) == mask)
            return 1;
    }
    return 0;
}

int io_poll_clr32(uintptr_t base, u32 offset, u32 mask, u32 loops)
{
    while (loops--) {
        if ((io_read32_offset(base, offset) & mask) == 0)
            return 1;
    }
    return 0;
}
