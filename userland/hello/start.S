    .syntax unified
    .arm
    .section .text.start,"ax"
    .global _start
_start:
    /* Pick a stack from where this code is actually running: 0x30000800 means
     * U-Boot put us in its download buffer, anything lower means the Samsung
     * bootloader did. pc-relative, so no memory is read to decide. */
    adr     r4, _start
    ldr     r5, =0x30000000
    cmp     r4, r5
    ldrlo   sp, =0x10040000
    ldrhs   sp, =0x30040000
    .global c_entry
    bl      c_entry
1:  b   1b
    .ltorg
