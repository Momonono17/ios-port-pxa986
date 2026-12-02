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
 * entry are two different things in an ARM kernel image. */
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

    /DISCARD/ : { *(.ARM.exidx*) *(.ARM.attributes) *(.comment) }
}
