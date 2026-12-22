/* Per-mode stacks and the two small helpers the exception trampolines call.
 *
 * These used to live in boot/start.S, after the vector table. They were moved
 * here on purpose: an assembler file that opens another section after the
 * table is one directive away from switching the rest of the file to Thumb and
 * losing the entry point (which is what broke the build twice). Keeping
 * start.S to the table and the trampolines makes that impossible, and
 * tools/check_start_s.py enforces it.
 *
 * One stack per ARM mode, in .bss. 16 KiB for SVC (the C world runs there),
 * 4 KiB for each exception mode. The tops are aligned to 8 bytes because the
 * AAPCS wants an 8-byte aligned stack.
 */

#include "types.h"
#include "pxa986.h"

#define SVC_STACK_SIZE  (16u * 1024u)
#define EXC_STACK_SIZE  (4u * 1024u)

/* The stacks grow down: start.S loads the *tops* into SP with `ldr sp, =X`,
 * which is a PC-relative literal load of the address of X. So each top
 * symbol must sit exactly at the end of its array: declaring it right after
 * the array, as a zero-length object, is what gives that. Neither is static,
 * so the assembler can reference them.
 *
 * tools/check_pe.py checks the linked image: the five tops must be 8-byte
 * aligned, in .bss, and in ascending address order. */
/* What the bootloader left in r2 (the ATAG pointer), saved by start.S before
 * anything else ran. 0 when the bootloader passes nothing. */
u32 pe_boot_r2;

u8 pe_svc_stack[SVC_STACK_SIZE] __attribute__((aligned(8)));
u8 pe_svc_stack_top[0];

u8 pe_irq_stack[EXC_STACK_SIZE] __attribute__((aligned(8)));
u8 pe_irq_stack_top[0];

u8 pe_fiq_stack[EXC_STACK_SIZE] __attribute__((aligned(8)));
u8 pe_fiq_stack_top[0];

u8 pe_abt_stack[EXC_STACK_SIZE] __attribute__((aligned(8)));
u8 pe_abt_stack_top[0];

u8 pe_und_stack[EXC_STACK_SIZE] __attribute__((aligned(8)));
u8 pe_und_stack_top[0];

/* void pe_context_switch(u32 *save_sp, u32 new_sp)
 * Saves the callee-saved registers on the current stack, stores SP in
 * *save_sp, then restores the context at new_sp and returns into it. */
__attribute__((naked)) void pe_context_switch(u32 *save_sp, u32 new_sp)
{
    (void)save_sp;
    (void)new_sp;
    __asm__ volatile(
        "push    {r4-r11, lr}\n"
        "str     sp, [r0]\n"
        "mov     sp, r1\n"
        "pop     {r4-r11, lr}\n"
        "bx      lr\n");
}

/* void pe_usleep_loops(u32 loops): crude busy wait, replaced once the
 * Cortex-A9 global timer is running. */
__attribute__((naked)) void pe_usleep_loops(u32 loops)
{
    (void)loops;
    __asm__ volatile(
        "cmp     r0, #0\n"
        "beq     2f\n"
        "1:  subs    r0, r0, #1\n"
        "bne     1b\n"
        "2:  bx      lr\n");
}
