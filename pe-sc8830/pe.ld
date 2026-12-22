/* Platform expert link script for Spreadtrum SC8830 (SM-T113, goyavewifi).
 *
 * Default load address is 0x80008000 (DRAM starts at 0x80000000).
 */
ENTRY(_start)
SECTIONS
{
    . = DEFINED(PE_LOAD_ADDR) ? PE_LOAD_ADDR : 0x80008000;

    .text : {
        pe_link_addr = .;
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
