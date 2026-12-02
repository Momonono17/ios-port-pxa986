/* Smoke test for the SM-T110 boot path: the smallest kernel that can prove
 * the bootloader runs our code.
 *
 * Nothing here is C, no RAM is used except one word on a stack, and the only
 * output is a pin driven high then toggling. If this image still gives the
 * Samsung logo and a reset, then the bootloader is not executing our code at
 * all (wrong load address, a signature check, or a payload it does not
 * accept), and no amount of kernel work will change that.
 *
 * Output: GP1_3, which is the backlight on this tablet. A blinking screen is
 * a heartbeat: it needs no serial port and no working display driver.
 */
    .syntax unified
    .arm
    .text

/* The vector table, for the bootloader that jumps to the image start. */
    .align 5
    .global smoke_vectors
smoke_vectors:
    b   smoke_start
    b   smoke_hang
    b   smoke_hang
    b   smoke_hang
    b   smoke_hang
    b   smoke_hang
    b   smoke_hang
    b   smoke_hang

/* Entry point, 0x20 bytes in, for a bootloader that uses the ELF header's
 * entry field (like a Linux kernel's zImage convention). */
    .align 2
    .global _start
    .global smoke_start
_start:
smoke_start:
    /* A stack at the top of the first 16 MiB of DRAM. DRAM is mapped at 0 with
     * the MMU off, and the first 16 MiB are below the kernel, so this cannot
     * overwrite anything the bootloader is reading. */
    ldr     sp, =0x00F00000

    /* GP1_3 -> function 1 (GPIO), direction out. The GPIO block is at
     * 0xD4019000; GPDR1 is +0x0C + 4, GAFR1_L is +0x54 + 4. */
    ldr     r0, =0xD4019000
    ldr     r1, [r0, #0x58]         /* GAFR1_L */
    bic     r1, r1, #(3 << 6)       /* bits 6-7 = GP1_3 */
    orr     r1, r1, #(1 << 6)       /* 01 = alternate function 1 (GPIO) */
    str     r1, [r0, #0x58]
    ldr     r1, [r0, #0x10]         /* GPDR1 */
    orr     r1, r1, #(1 << 3)
    str     r1, [r0, #0x10]

    /* Blink: GPSR1 (+0x1C) sets GP1_3, GPCR1 (+0x28) clears it. One bit set
     * is one pin, so the other GPIOs are untouched. */
    mov     r2, #(1 << 3)
blink:
    str     r2, [r0, #0x1C]         /* GP1_3 high */
    mov     r5, #0x00080000
1:  subs    r5, r5, #1
    bne     1b
    str     r2, [r0, #0x28]         /* GP1_3 low */
    mov     r5, #0x00080000
2:  subs    r5, r5, #1
    bne     2b
    b       blink

smoke_hang:
    b       smoke_hang
