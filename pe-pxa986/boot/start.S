/* ARM Cortex-A9 boot and exception vectors for the PXA986 platform expert.
 *
 * Layout of the image, which is what makes it flashable as a kernel:
 *   offset 0    the 8 ARM exception vectors (32 bytes)
 *   after them  _start, the kernel entry point the bootloader jumps to
 *
 * The kernel goes into a boot.img at 0x10008000 with the MMU off; the
 * bootloader jumps to the load address, which is why _start is reachable from
 * the reset vector and the vectors stay at the start. */
    .syntax unified
    .arm
    .text

    .global _start
    .type _start, %function
    .global pe_vectors
    .global pe_vector_table

    .extern pe_main
    .extern pe_irq_handler
    .extern pe_fiq_handler
    .extern pe_undefined_handler
    .extern pe_abort_handler
    .extern pe_svc_handler
    .extern __bss_start
    .extern __bss_end
    .extern pe_boot_r2

/* Each vector is a 4-byte branch to a trampoline further down in .text, so
 * the table itself stays exactly 32 bytes. The table sits at the very start
 * of the image, which is where the PE sets VBAR (and where a reset starts
 * executing if the bootloader jumps to the image without setting VBAR).
 *
 * Two rules keep this table intact:
 *   - .text is opened once, at the top of the file, followed by .arm. With
 *     unified syntax a .text directive also selects the instruction set, so a
 *     later one can silently switch the rest of the file to Thumb and the
 *     branches become 16-bit;
 *   - nothing that emits code comes before it, or the table would not be at
 *     the start of the image. */
    .align 5
pe_vector_table:
pe_vectors:
    b   reset_vector
    b   undefined_vector
    b   svc_vector
    b   prefetch_abort_vector
    b   data_abort_vector
    b   reserved_vector
    b   irq_vector
    b   fiq_vector

/* _start is the kernel's entry point (zImage/Image convention), so it must
 * NOT be at the image start: Android's bootloader, and a boot.img header,
 * expect the first 32 bytes to be the vector table, and putting _start there
 * would also shift every vector by 4 bytes.
 *
 * To reach it, the reset vector below jumps to _start. */
    .align 2
    .global _start
_start:
reset_vector:
    /* Entry point: MMU off, VBAR still unknown.
     *
     * The ARM boot protocol passes the ATAG pointer in r2; the bootloader on
     * this tablet may or may not do it. Save it before anything else clears
     * the registers, and let C decide whether it points at a valid list. */
    ldr     r0, =pe_boot_r2
    str     r2, [r0]

    /* Set up one stack per mode, then go to C. */
    cpsid   if
    ldr     sp, =pe_und_stack_top
    cps     #0x12                   /* IRQ */
    ldr     sp, =pe_irq_stack_top
    cps     #0x11                   /* FIQ */
    ldr     sp, =pe_fiq_stack_top
    cps     #0x17                   /* Abort */
    ldr     sp, =pe_abt_stack_top
    cps     #0x1B                   /* Undefined */
    ldr     sp, =pe_und_stack_top
    cps     #0x13                   /* SVC */
    ldr     sp, =pe_svc_stack_top

    /* The bootloader may leave the CPU in whatever state Android left it:
     * no caches, no MMU, no FPU, no alignment fixups. Do not rely on that. */
    mov     r0, #0
    mcr     p15, 0, r0, c1, c0, 0   /* SCTLR: MMU, caches and branches off */
    mcr     p15, 0, r0, c7, c5, 0   /* invalidate I-cache */
    mcr     p15, 0, r0, c8, c7, 0   /* invalidate TLBs */
    dsb
    isb

    ldr     r0, =__bss_start
    ldr     r1, =__bss_end
    mov     r2, #0
1:  cmp     r0, r1
    strlo   r2, [r0], #4
    blo     1b

    /* Vector base. The PE links at 0x10008000, but this bootloader may load
     * the image elsewhere (U-Boot uses 0x30000800), and with the default base
     * of 0 every exception lands on whatever happens to be at address 0 --
     * a reset with nothing on the port. Point VBAR at the table that is
     * actually here, found with adr so it works at any address. */
    adr     r0, pe_vectors
    mcr     p15, 0, r0, c12, c0, 0
    isb

    cpsie   i
    ldr     r0, =pe_main
    mov     lr, pc
    bx      r0
8:  b       8b

/* --- exception trampolines: build the frame, call C, restore ----------- */
.macro SAVE_CALLER
    push    {r0-r3, r12, lr}
    mov     r0, sp
.endm

.macro RESTORE_CALLER
    pop     {r0-r3, r12, lr}
.endm

undefined_vector:
    SAVE_CALLER
    bl      pe_undefined_handler
    RESTORE_CALLER
    subs    pc, lr, #4

svc_vector:
    SAVE_CALLER
    bl      pe_svc_handler
    RESTORE_CALLER
    movs    pc, lr

prefetch_abort_vector:
    SAVE_CALLER
    sub     r1, lr, #4
    mov     r0, sp
    bl      pe_abort_handler
    RESTORE_CALLER
    subs    pc, lr, #4

data_abort_vector:
    SAVE_CALLER
    sub     r1, lr, #8
    mov     r0, sp
    bl      pe_abort_handler
    RESTORE_CALLER
    subs    pc, lr, #8

reserved_vector:
    b       reserved_vector

irq_vector:
    /* IRQ mode: LR_irq = return address, SPSR_irq = interrupted CPSR.
     * Switch to SVC mode and build a full frame there. */
    sub     lr, lr, #4
    srsdb   sp!, #0x13
    cps     #0x13
    push    {r0-r12, lr}
    and     r1, sp, #4              /* keep the stack 8-byte aligned */
    sub     sp, sp, r1
    push    {r1, lr}
    mov     r0, sp
    bl      pe_irq_handler
    pop     {r1, lr}
    add     sp, sp, r1
    pop     {r0-r12, lr}
    rfeia   sp!

fiq_vector:
    sub     lr, lr, #4
    srsdb   sp!, #0x13
    cps     #0x13
    push    {r0-r12, lr}
    and     r1, sp, #4
    sub     sp, sp, r1
    push    {r1, lr}
    mov     r0, sp
    bl      pe_fiq_handler
    pop     {r1, lr}
    add     sp, sp, r1
    pop     {r0-r12, lr}
    rfeia   sp!

/* Stacks live in C (boot/stacks.c), so the assembler file has no .section
 * after the vector table. The rules in tools/check_start_s.py hold that. */
