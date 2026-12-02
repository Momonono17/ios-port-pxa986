/* Platform expert link script: this image becomes the kernel of a boot.img.
 *
 * Layout, and why each part is where it is:
 *   . = 0x10008000   the load address the bootloader uses for the kernel
 *   .text first      the 8 exception vectors must be the first 32 bytes, so
 *                    start.S puts them at the top of .text
 *   .data            read-write data, copied by the linker into the image
 *   .bss             stacks and globals, zeroed by _start (boot/start.S)
 *
 * ENTRY(_start) is the kernel entry point, not offset 0: the vectors and the
 * entry are two different things in an ARM kernel image.
 *
 * A second copy of the first page is also emitted at 0x10000000 (see the
 * .altboot section below). It costs 4 KiB and covers the case where this
 * bootloader loads the kernel at the start of DRAM rather than at
 * 0x10008000: without it, the CPU executes whatever byte 0 is, which is
 * indistinguishable from a bootloader that refused the kernel. */
ENTRY(_start)
SECTIONS
{
    . = 0x10008000;

    .text : {
        /* The vector table is reached by the hardware, not by a call: keep it
         * whatever the linker thinks about references. */
        KEEP(*(.text.pe_vectors))
        *(.text*)
        *(.rodata*)
    }

    .data : { *(.data*) }

    .bss : {
        __bss_start = .;
        *(.bss*)
        *(COMMON)
        . = ALIGN(8);
        __bss_end = .;
    }

    /* A relocatable duplicate of the first page, placed at 0x10000000.
     * tools/make_bootimg.py puts it in the image as `second`; it is identical
     * code, so whichever address the bootloader used, the vectors and the
     * entry point are there. The page is copied verbatim, which is sound
     * because the code in it uses only PC-relative branches and absolute
     * loads, never a PC-relative address of a data object. */
    .altboot 0x10000000 : AT(LOADADDR(.bss) + SIZEOF(.bss)) {
        /* Two separate INPUT_SECTION specs on purpose: in one KEEP() the
         * linker places the listed sections in the order it meets them in the
         * objects, which put _start before the vector table. Here the order
         * is the one written. */
        KEEP(*(.text.pe_vectors))
        . = ALIGN(4);
        KEEP(*(.text.pe_start))
        __altboot_start = ADDR(.altboot);
        __altboot_end = .;
    }

    /DISCARD/ : { *(.ARM.exidx*) *(.ARM.attributes) *(.comment) }
}
