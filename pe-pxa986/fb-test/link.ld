/* U-Boot loads Android kernels at 0x30000800 (seen on the Tab 3 Lite), the
 * Samsung bootloader at 0x10008000. The code is linked for the first and is
 * position independent (PC-relative branches and literals only), so the same
 * binary also runs at the second: tools/mkfbimg.py --addr picks which one the
 * image header declares. */
ENTRY(_start)
SECTIONS {
    /DISCARD/ : { *(.note*) *(.comment) }
    . = 0x30000800;
    .text : { KEEP(*(.text.start)) *(.text*) }
    .rodata : { *(.rodata*) }
    .data : { *(.data*) }
    .bss : { *(.bss*) }
}
