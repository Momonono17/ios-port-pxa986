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
         * be jumped to directly and recognised in a hex dump.
         *
         * KEEP is what makes this true. `--gc-sections` does not know that the
         * entry section is reachable: the only thing that refers to _start is the
         * entry point in the ELF header, which is not a relocation. So the whole
         * section was collected and the image began with the code of the next
         * function -- no branch, no "GDBOOT", and the word after the string was an
         * instruction (0xe320f000) that looked like a plausible offset. */
        KEEP(*(.text.entry))
        *(.text .text.*)
    }

    .rodata : { *(.rodata .rodata.*) }

    .data : { *(.data .data.*) . = ALIGN(4); }

    /* NOLOAD: .bss occupies no bytes in the file, so it must not move the end of
     * the image. Without this, __gdboot_end counted the 4 KiB stack and the
     * payload offset came out at 5040 in a 930-byte blob -- the loader would
     * have read the Mach-O header 4 KiB past the end of everything. */
    .bss (NOLOAD) : {
        __bss_start = .;
        *(.bss .bss.*)
        *(COMMON)
        __bss_end = .;
    }

    /* The appended kernel goes right after the last byte of the file, so the
     * offset is taken from a segment, not from a symbol placed after .bss:
     * NOLOAD stops .bss from being written, but the location counter still
     * moves past it, so `.` after the section is 5040 in a 930-byte blob. The
     * end of the last loaded section is the end of the file. */
    __gdboot_end = ADDR(.data) + SIZEOF(.data);
    ASSERT(__gdboot_end > ADDR(.text), "__gdboot_end is before the code")

    /DISCARD/ : { *(.comment) *(.note*) *(.ARM.attributes) }
}
