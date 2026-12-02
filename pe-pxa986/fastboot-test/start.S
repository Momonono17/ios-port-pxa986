    .syntax unified
    .arm
    .section .text.start,"ax"
    .global _start
_start:
    mov r0, #0          @ return value for the caller (U-Boot)
    bx  lr              @ hand control back to U-Boot
