/* U-Boot loads Android kernels at 0x30000800 (seen on the Tab 3 Lite). */
ENTRY(_start)
SECTIONS {
    /DISCARD/ : { *(.note*) *(.comment) }
    . = 0x30000800;
    .text : { KEEP(*(.text.start)) *(.text*) }
    .rodata : { *(.rodata*) }
    .data : { *(.data*) }
    .bss : { *(.bss*) }
}
