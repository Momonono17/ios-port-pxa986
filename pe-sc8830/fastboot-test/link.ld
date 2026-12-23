/* SC8830 / SM-T113: DRAM at 0x80000000, Android boot image kernel at base + 0x8000.
   UNVERIFIED on the tablet (base 0x80000000 comes from a pasted note and the goyave TWRP header offsets). */
ENTRY(_start)
SECTIONS {
    /DISCARD/ : { *(.note*) *(.comment) }
    . = 0x80008000;
    .text : { KEEP(*(.text.start)) *(.text*) }
    .rodata : { *(.rodata*) }
    .data : { *(.data*) }
    .bss : { *(.bss*) }
}
