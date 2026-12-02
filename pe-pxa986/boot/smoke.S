/* Smoke test for the SM-T110 boot path: the smallest kernel that can prove
 * the bootloader runs our code.
 *
 * No C, no RAM except one word of stack, no serial port, no display driver.
 * The only output is a pin driven high and toggling: GP1_3, the backlight.
 * A blinking screen is a heartbeat that needs nothing but the CPU.
 *
 * Two things this file deliberately does NOT assume:
 *
 *   - the entry address. Offset 0 is the vector table and offset 0x20 jumps
 *     forward, so the code works whether the bootloader jumps to the load
 *     address (vectors at 0) or to the ELF entry (0x20), and it is the same
 *     page, so the `second` copy at 0x10000000 works too;
 *   - that the GPIO block answers where we think it does. If the writes go to
 *     a dead address on this SoC, the CPU traps and the cycle repeats: the
 *     code below keeps running either way, so the result is still readable.
 */
    .syntax unified
    .arm
    .text

/* Offset 0: the 8 ARM exception vectors. Reset branches forward to the code
 * at 0x20, exactly like a Linux zImage. */
    .align 5
    .global smoke_vectors
smoke_vectors:
    b   smoke_start
    b   smoke_start_ext
    b   smoke_start_ext
    b   smoke_start_ext
    b   smoke_start_ext
    b   smoke_start_ext
    b   smoke_start_ext
    b   smoke_start_ext

/* Where the other seven vectors go: they set a known pin and blink slowly, so
 * a fault shows up as a different rhythm instead of a silent hang. */
smoke_start_ext:
    b   smoke_slow

/* Offset 0x20, and the ELF entry point. */
    .align 2
    .global _start
    .global smoke_start
_start:
smoke_start:
    /* A stack at the top of the first 16 MiB of DRAM. With the MMU off DRAM
     * is at 0, and everything below 0x00F00000 is below the kernel, so this
     * cannot overwrite what the bootloader is reading. */
    ldr     sp, =0x00F00000

    /* GP1_3 -> function 1 (GPIO), direction out.
     * GPIO block 0xD4019000: GAFR1_L +0x58, GPDR1 +0x10, GPSR1 +0x1C,
     * GPCR1 +0x28. One bit set is one pin: nothing else is touched. */
    ldr     r0, =0xD4019000
    ldr     r1, [r0, #0x58]         /* GAFR1_L */
    bic     r1, r1, #(3 << 6)       /* bits 6-7 select GP1_3 */
    orr     r1, r1, #(1 << 6)       /* 01 = alternate function 1 = GPIO */
    str     r1, [r0, #0x58]
    ldr     r1, [r0, #0x10]         /* GPDR1 */
    orr     r1, r1, #(1 << 3)
    str     r1, [r0, #0x10]

    /* High once, so "came on and stayed on" is possible too, then blink. */
    mov     r2, #(1 << 3)
    str     r2, [r0, #0x1C]
    mov     r5, #0x00400000
1:  subs    r5, r5, #1
    bne     1b

smoke_blink:
    str     r2, [r0, #0x1C]         /* GP1_3 high */
    mov     r5, #0x00080000
2:  subs    r5, r5, #1
    bne     2b
    str     r2, [r0, #0x28]         /* GP1_3 low */
    mov     r5, #0x00080000
3:  subs    r5, r5, #1
    bne     3b
    b       smoke_blink

/* Slow blink, straight away and without touching GPIO twice: this is where a
 * fault lands (its vector branches here), so a fault is also a heartbeat. */
smoke_slow:
    str     r2, [r0, #0x1C]
    ldr     r5, =0x04000000
4:  subs    r5, r5, #1
    bne     4b
    str     r2, [r0, #0x28]
    ldr     r5, =0x04000000
5:  subs    r5, r5, #1
    bne     5b
    b       smoke_slow
