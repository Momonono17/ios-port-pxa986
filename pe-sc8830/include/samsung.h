/* SM-T110 (goya) bootloader prerequisites: ATAGs and the second stage.
 *
 * A Samsung logo followed by an immediate reset is the bootloader's "the
 * kernel did not come up" path. On this tablet the stock boot.img carries a
 * second stage at 0x10F00000 that Android's kernel relies on; without it the
 * bootloader gives up. See notes/goya-second-stage.md.
 */
#ifndef PXA986_SAMSUNG_H
#define PXA986_SAMSUNG_H

#include "types.h"

typedef struct {
    int tags_ok;            /* a well-formed ATAG list with a core tag */
    u32 mem_start;
    u32 mem_size;
    u32 serial;
} samsung_boot_info_t;

/* The bootloader passes the ATAG pointer in r2; start.S saves it here. */
void samsung_set_tags(u32 tags_phys);

/* 1 if a valid ATAG list was found, 0 otherwise. Fills `info`. */
int samsung_check_tags(samsung_boot_info_t *info);

/* 1 if an ELF header is present at the second-stage address. */
int samsung_second_stage_present(void);

/* Call the second stage (r0 = ATAG pointer). 0 if it returned, -1 if absent. */
int samsung_run_second_stage(u32 tags_phys);

#endif
