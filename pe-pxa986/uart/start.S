    .syntax unified
    .arm
    .global _start
_start:
    ldr sp, =_stack_top
    bl  uart_main
1:  b   1b
