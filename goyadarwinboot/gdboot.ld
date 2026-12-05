/* Link script for GoyaDarwinBoot.
 *
 * Two addresses matter and neither is a guess:
 *
 *   - the image is linked where the boot.img header says it will be loaded.
 *     U-Boot's `fastboot boot` loads at 0x30000800 on this tablet (measured,
 *     notes/u-boot-verdict.md); Samsung's S-Boot uses 0x10008000. The Makefile
 *     passes the right one, so the same source serves both.
 *   - the stack and the kernel sit above it, in the first megabytes of DRAM,
 *     which both bootloaders leave alone.
 *
 * The blob is position-dependent: it contains absolute addresses, so it has to
 * run where it was linked. That is exactly what a bootloader gives it.
 */
ENTRY(_start)

SECTIONS
{
    . = LOAD_ADDR;

    .text : {
        /* Offset 0 must be the branch and the identity string, so the blob can
         * be jumped to directly and recognised in a hex dump. */
        *(.text.entry)
        *(.text .text.*)
    }

    .rodata : { *(.rodata .rodata.*) }

    .data : { *(.data .data.*) }

    .bss : {
        __bss_start = .;
        *(.bss .bss.*)
        *(COMMON)
        __bss_end = .;
    }

    /* The appended kernel goes after everything else. Kept as a symbol so the
     * builder knows where the payload starts without recomputing the layout. */
    __gdboot_end = .;

    /DISCARD/ : { *(.comment) *(.note*) *(.ARM.attributes) }
}
