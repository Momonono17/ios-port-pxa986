    .syntax unified
    .arm
    .section .text.start,"ax"
    .global _start
_start:
    ldr r0, =0xD420B000      @ LCD base
    ldr r1, [r0, #0x20]      @ GRA_START_ADDR (framebuffer set by U-Boot)
    ldr r2, [r0, #0x24]      @ GRA_PITCH (bytes per line)
    ldr r3, [r0, #0x2C]      @ GRA_VSIZE (lines)
    and r3, r3, r3, lsr #0   @ keep as is
    ldr r4, =0x7FF
    and r3, r3, r4           @ lines (bits 10:0)
    mul r5, r2, r3           @ bytes in framebuffer
    cmp r1, #0
    beq hang                 @ no framebuffer: spin
    ldr r6, =0xFFFF00FF      @ magenta-ish fill, visible in most formats
    add r5, r1, r5
1:  str r6, [r1], #4
    cmp r1, r5
    blo 1b
hang:
    b hang
    .ltorg
