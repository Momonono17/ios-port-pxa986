/* Platform expert link script.
 * The image is entered at 0x10008000 (the U-Boot image address used by the
 * T110), MMU off, so the vector table is the first thing in the file and the
 * entry point is _start. Stacks live in .bss and are allocated at link time. */
ENTRY(_start)
SECTIONS
{
    . = 0x10008000;

    .text : {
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
