    .syntax unified
    .arm
    .section .text.start,"ax"
    .global _start
_start:
    ldr sp, =0x30040000      @ scratch stack inside the fastboot download buffer
    bl  c_main
1:  b   1b
    .ltorg
