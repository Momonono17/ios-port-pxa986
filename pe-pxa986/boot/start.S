/* ARM Cortex-A9 boot and exception vectors for the PXA986 platform expert.
 * The image is loaded and entered at PXA_DRAM_PE_LOAD with the MMU off, so
 * the vectors are placed at the very start of the image and VBAR is pointed
 * at them as soon as possible. */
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

_start:
reset_vector:
    /* Entry point: MMU off, VBAR still unknown. Set up one stack per mode,
     * then go to C. */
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
