/* Samsung SM-T110 (goya) bootloader prerequisites, as far as they can be done
 * from a kernel: the parts of what the stock boot.img puts in place before
 * Android's kernel starts.
 *
 * Why this file exists: on this tablet, replacing the kernel with one that
 * does not do these things gives a Samsung logo and then a reset -- the
 * bootloader's "kernel did not come up" path. The stock boot.img carries:
 *
 *   1. a SECOND stage (a small ELF, "second") that the bootloader loads at
 *      0x10F00000 and that the kernel can jump to; on goya it brings up the
 *      DRAM controller's power-down state and the PMIC rails the AP needs;
 *   2. an ATAG list at 0x10000100 with the memory size and the serial number;
 *   3. a kernel that sets up a stack in every mode and clears .bss before it
 *      touches C -- already done in boot/start.S.
 *
 * (1) is the one that matters. It cannot be guessed: it has to be extracted
 * from the tablet's own boot.img. tools/extract_bootimg.py pulls it out and
 * this file writes it back into the image we build.
 *
 * Until that second stage is in place, a Samsung logo with an immediate reset
 * is the expected result, not a bug in the kernel's C code.
 */

#include "pxa986.h"
#include "types.h"
#include "io.h"
#include "samsung.h"

/* Where the bootloader puts the second stage and the ATAG list on goya. */
#define GOYA_SECOND_ADDR   0x10F00000u
#define GOYA_TAGS_ADDR     0x10000100u

/* ATAG layout (ARM boot protocol, as used by this bootloader). */
#define ATAG_CORE          0x54410001u
#define ATAG_MEM           0x54410002u
#define ATAG_SERIAL        0x54410006u
#define ATAG_NONE          0x00000000u

typedef struct {
    u32 size;
    u32 tag;
    u32 data[4];
} atag_t;

static const atag_t *g_tags;

/* The bootloader may pass the ATAG pointer in r2; boot/start.S keeps r2 in
 * this variable before it clears the registers. */
void samsung_set_tags(u32 tags_phys)
{
    if (tags_phys >= GOYA_TAGS_ADDR && tags_phys < GOYA_TAGS_ADDR + 0x1000u)
        g_tags = (const atag_t *)(uintptr_t)tags_phys;
    else
        g_tags = (const atag_t *)(uintptr_t)GOYA_TAGS_ADDR;
}

/* Walk the ATAG list. Returns 1 if a well-formed list with a core tag was
 * found, 0 otherwise: a zero result means the bootloader did not pass tags,
 * which is what a second-stage boot looks like. */
int samsung_check_tags(samsung_boot_info_t *info)
{
    const atag_t *t = g_tags;
    u32 guard = 0;

    info->tags_ok = 0;
    info->mem_size = 0;
    info->mem_start = 0;
    info->serial = 0;

    if (!t)
        return 0;

    while (guard++ < 64u) {
        if (t->tag == ATAG_NONE)
            break;
        if (t->size < 2u || t->size > 16u)
            return 0;                   /* not an ATAG list */

        if (t->tag == ATAG_CORE) {
            info->tags_ok = 1;
        } else if (t->tag == ATAG_MEM) {
            info->mem_size = t->data[0];
            info->mem_start = t->data[1];
        } else if (t->tag == ATAG_SERIAL) {
            info->serial = t->data[0];
        }
        t = (const atag_t *)((const u32 *)t + t->size);
    }
    return info->tags_ok;
}

/* Is there something at the second-stage address? A bootloader that loaded a
 * second stage leaves a small ELF header there ("\x7fELF"); an empty or
 * unmapped address reads as 0 or all-ones. */
int samsung_second_stage_present(void)
{
    u32 magic = io_read32(GOYA_SECOND_ADDR);

    return magic == 0x464C457Fu;        /* 0x7f 'E' 'L' 'F' little-endian */
}

/* Jump to the second stage and come back.
 *
 * The stock second stage is a small ELF built for this board; it is called
 * with the ATAG pointer in r0, like a kernel, and returns. If it never
 * returns, that is a hang here, which is still better than a reset with no
 * explanation: the serial log (when there is one) shows this line was the
 * last.
 *
 * HOOK(second): the exact calling convention has to be confirmed from the
 * disassembly of the stock second stage; this follows the ARM kernel
 * convention (r0 = tags, MMU off, caches off). */
int samsung_run_second_stage(u32 tags_phys)
{
    typedef void (*second_fn)(u32);

    if (!samsung_second_stage_present())
        return -1;

    ((second_fn)(uintptr_t)GOYA_SECOND_ADDR)(tags_phys);
    return 0;
}
