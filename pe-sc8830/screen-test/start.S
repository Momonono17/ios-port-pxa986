/* SM-T113 (goyavewifi, SC8830): the smallest image that proves the Samsung bootloader runs our code.
 *
 * It fills the screen with red, green, blue, white in turn, forever. No C, no stack, no driver:
 * the framebuffer is the one the bootloader leaves at 0x9EEF4000 (1024x600, reserved 0x708000 bytes).
 * We do not know whether it is 16 or 32 bits per pixel, so the top half of every frame is written
 * as RGB565 pairs and the bottom half as XRGB8888: at least one half shows the colour.
 * UNVERIFIED on the tablet: the framebuffer address comes from notes/registres-sc8830-t113.md.
 *
 * Layout of a Linux zImage (the first words), which the stock image of this family uses and a
 * bootloader may inspect: 8 words of NOP, a branch at 0x20, the magic 0x016F2818 at 0x24. */
    .syntax unified
    .arm
    .section .text.start,"ax"
    .global _start
_start:
    .rept 8
    mov     r0, r0
    .endr
    b       main                    @ 0x20
    .word   0x016F2818              @ 0x24 zImage magic
    .word   _start                  @ 0x28 start
    .word   _end                    @ 0x2c end
main:
    cpsid   if
    ldr     r5, =colours
1:  ldmia   r5!, {r6, r7}           @ r6 = word for the RGB565 half, r7 = word for the XRGB8888 half
    cmp     r6, #0
    beq     main
    ldr     r4, =0x9EEF4000
    ldr     r8, =0x000E1000         @ half of 0x708000 bytes, in words: 0x708000 / 2 / 4
    mov     r9, r8
2:  str     r6, [r4], #4
    subs    r9, r9, #1
    bne     2b
    mov     r9, r8
3:  str     r7, [r4], #4
    subs    r9, r9, #1
    bne     3b
    ldr     r9, =0x01000000         @ a second or so (caches are off, so slow)
4:  subs    r9, r9, #1
    bne     4b
    b       1b
    .ltorg
colours:
    .word   0xF800F800, 0x00FF0000  @ red
    .word   0x07E007E0, 0x0000FF00  @ green
    .word   0x001F001F, 0x000000FF  @ blue
    .word   0xFFFFFFFF, 0x00FFFFFF  @ white
    .word   0, 0
    .global _end
_end:
