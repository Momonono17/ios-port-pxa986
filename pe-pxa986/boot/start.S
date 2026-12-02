/* ARM Cortex-A9 boot and exception vectors for the PXA986 platform expert.
 * The image is loaded and entered at PXA_DRAM_PE_LOAD with the MMU off, so
 * the vectors are placed at the very start of the image and VBAR is pointed
 * at them as soon as possible. */
    .syntax unified
    .arm

    .global _start
    .type _start, %function
    .global pe_vectors
    .global pe_vector_table
    .global pe_context_switch
    .global pe_usleep_loops
    .type pe_context_switch, %function
    .type pe_usleep_loops, %function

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
 * .text is NOT opened here on purpose: with unified syntax, a .text directive
 * in the middle of a file also switches the instruction set to Thumb, so the
 * eight branches would be assembled 16-bit (4 bytes each) and the layout
 * would be wrong. The file starts in .text already, and .arm above pins the
 * mode for everything that follows. */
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
    ldr     sp, =_und_stack_top
    cps     #0x12                   /* IRQ */
    ldr     sp, =_irq_stack_top
    cps     #0x11                   /* FIQ */
    ldr     sp, =_fiq_stack_top
    cps     #0x17                   /* Abort */
    ldr     sp, =_abt_stack_top
    cps     #0x1B                   /* Undefined */
    ldr     sp, =_und_stack_top
    cps     #0x13                   /* SVC */
    ldr     sp, =_svc_stack_top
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

/* void pe_context_switch(u32 *save_sp, u32 new_sp)
 * Saves callee-saved registers on the current stack, stores SP in *save_sp,
 * then restores the context of new_sp and returns into it. */
pe_context_switch:
    push    {r4-r11, lr}
    str     sp, [r0]
    mov     sp, r1
    pop     {r4-r11, lr}
    bx      lr

/* void pe_usleep_loops(u32 loops): crude busy wait, replaced once the
 * Cortex-A9 global timer is running. */
pe_usleep_loops:
    cmp     r0, #0
    beq     2f
9:  subs    r0, r0, #1
    bne     9b
2:  bx      lr

/* --- stacks ------------------------------------------------------------ */
    .section .bss.pe_stacks, "aw", %nobits
    .align 4
    .space  0x4000
_svc_stack_top:
    .space  0x1000
_irq_stack_top:
    .space  0x1000
_fiq_stack_top:
    .space  0x1000
_abt_stack_top:
    .space  0x1000
_und_stack_top:
