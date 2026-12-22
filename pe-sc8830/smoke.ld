/* Link script for the smoke test (boot/smoke.S): one page of code at the
 * kernel load address, nothing else. */
ENTRY(_start)
SECTIONS
{
    . = 0x10008000;
    .text : { KEEP(*(.text*)) }
    /DISCARD/ : { *(.ARM.exidx*) *(.ARM.attributes) *(.comment) }
}
