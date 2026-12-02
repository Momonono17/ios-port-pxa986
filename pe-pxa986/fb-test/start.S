    .syntax unified
    .arm
    .section .text.start,"ax"
    .global _start
_start:
    /* The stack must be somewhere writable that is not the code. Two cases:
     *
     *  - U-Boot's `fastboot boot` loads at 0x30000800, and the download buffer
     *    is big enough that 0x30040000 is inside it;
     *  - the Samsung bootloader loads at 0x10008000, where 0x30040000 is
     *    likely not even RAM.
     *
     * So the stack is chosen from the address this code is actually running
     * at, not from a constant: pc-relative arithmetic, no memory needed. */
    adr     r4, _start
    ldr     r5, =0x30000000
    cmp     r4, r5
    ldrlo   sp, =0x10040000     @ running low: 4 MiB above the Samsung load address
    ldrhs   sp, =0x30040000     @ running at 0x30000000: inside U-Boot's buffer
    bl      c_main
1:  b   1b
    .ltorg
