ENTRY(_start)
SECTIONS {
    . = 0x10008000;
    .text : { *(.text*) }
    .rodata : { *(.rodata*) }
    .data : { *(.data*) }
    .bss : { *(.bss*) }
    . = ALIGN(8);
    . = . + 0x4000;
    _stack_top = .;
}
