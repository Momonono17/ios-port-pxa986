/* Loaded by U-Boot's `fastboot boot` at 0x30000800, or by the Samsung
 * bootloader at 0x10008000: the header decides, the code is position
 * independent (PC-relative branches and literals only). */
ENTRY(_start)
SECTIONS {
    /DISCARD/ : { *(.note*) *(.comment) *(.ARM.exidx*) }
    . = 0x30000800;
    .text : { KEEP(*(.text.start)) *(.text*) }
    .rodata : { *(.rodata*) }
    .data : { *(.data*) }
    .bss : { *(.bss*) *(COMMON) }
}
