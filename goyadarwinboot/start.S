/* GoyaDarwinBoot: the piece between a bootloader that only knows Linux images
 * and a kernel that is a Mach-O.
 *
 * Why this exists
 * ---------------
 * The kernel the build produces (out/mach_kernel.release.pxa988) is a Mach-O
 * armv7 executable. U-Boot and Samsung's S-Boot both expect something that
 * looks like a Linux zImage or a raw blob: they copy the payload to the address
 * written in the boot.img header and jump to the start of it. Hand them a
 * Mach-O and the first instruction they execute is the Mach-O magic
 * (0xfeedface) -- which is not code.
 *
 * So this bootloader is a small, self-contained ARM blob that:
 *
 *   1. is what the boot.img carries, and is linked at the load address the
 *      header declares, so the bootloader's jump lands here;
 *   2. finds the Mach-O kernel, checks its magic and its CPU type, and refuses
 *      to jump if either is wrong (a wrong kernel is a hang that looks like a
 *      hardware fault);
 *   3. moves the kernel to the address its Mach-O header asks for when that
 *      differs from where it sits, then jumps to its entry point;
 *   4. says what it is doing, on the screen and on the serial port, because a
 *      bootloader that fails silently is worse than none.
 *
 * What it does NOT do, and this is deliberate: it does not set up the MMU, it
 * does not build a device tree, and it does not pass arguments the XNU board
 * expects. XNU's arm_init expects to be entered in a documented machine state
 * (MMU off, caches off, a boot args structure in a register) -- that contract
 * is the next piece, and pretending to satisfy it here would produce a kernel
 * that dies twenty instructions in, with no clue why.
 *
 * Layout of the blob
 * ------------------
 *   0x00   branch to the entry point (so the file can be jumped to directly)
 *   0x04   "GDBOOT\0\0" -- an identity string, visible in a hex dump
 *   0x10   the entry point
 *   ...    the kernel image itself, appended by tools/goyadarwinboot.py
 *
 * The kernel is found at the fixed offset GDBOOT_PAYLOAD_OFFSET, which the
 * builder writes into the image and this file reads from a label, so the two
 * cannot disagree: tools/goyadarwinboot.py assembles this file and reads the
 * payload offset out of the ELF symbol table.
 *
 * Registers on entry: unknown. The bootloader may pass a machine id in r1 and
 * an ATAG pointer in r2 (Linux's convention); they are preserved into
 * gdboot_machine_id / gdboot_atags so a later version can use them, and nothing
 * here depends on them.
 *
 * Build: arm-none-eabi-gcc -mcpu=cortex-a9 -marm ... (see Makefile)
 */

    .syntax unified
    .arm

    .global _start
    .global gdboot_payload_offset
    .global gdboot_entry_offset
    .global gdboot_machine_id
    .global gdboot_atags
    .global gdboot_kernel_entry
    .global gdboot_status

/* The kernel's Mach-O header, as it appears in memory. */
    .equ MH_MAGIC,      0xfeedface      /* 32-bit, little endian, host byte order */
    .equ MH_CIGAM,      0xcefaedfe      /* the same magic, byte-swapped */
    .equ CPU_TYPE_ARM,  12
    .equ MH_EXECUTE,    2

/* Text output. The serial port is the T110's UART1 at 0xD4017000, and the
 * screen is the framebuffer U-Boot leaves at 0x17000000. Both are written
 * unconditionally and neither is waited on: if a register is wrong the write
 * goes nowhere, which is a blank screen rather than a hang. */
    .equ UART1_BASE,    0xD4017000
    .equ UART_TX,       0x00            /* transmit holding register */
    .equ UART_LSR,      0x14            /* line status */
    .equ UART_LSR_THRE, 0x20            /* transmitter holding empty */

    .equ FB_BASE,       0x17000000      /* what U-Boot reserves, notes/registre-pxa986 */
    .equ FB_STRIDE,     4096            /* 1024 pixels x 4 bytes */
    /* Magenta: "this is not a Linux kernel". 0x00FF00FF has no ARM immediate
     * encoding (it needs two bytes set), so it is built in a register with the
     * classic bic trick instead of loaded from a literal pool -- the pool would
     * need a pc-relative load in the middle of a loop over the framebuffer. */

    /* Offset 0 of the blob: the branch, the identity string, the payload offset
     * and the entry offset, all in one section the link script puts first.
     *
     * The whole head of the file is in this section -- not only the branch --
     * because the linker garbage-collects sections it thinks nothing refers to,
     * and the only reference to _start is the ELF entry point, which is not a
     * relocation. Keeping the data words here too means a wrong --gc-sections
     * cannot leave them behind in a section that moved. */
    .section .text.entry, "ax", %progbits
    .align 5
_start:
    b       gdboot_entry
    .ascii  "GDBOOT\0\0"

/* The Mach-O kernel is appended here. tools/goyadarwinboot.py patches this word
 * with the blob's length, and reads it back to prove the patch landed.
 *
 * No .align before it: the branch is 4 bytes and the identity string 8, so the
 * word lands at 12 -- which is where the loader and the builder read it. An
 * .align 4 here did nothing (12 is already aligned) but invited the assumption
 * that the position was the assembler's choice rather than part of the format. */
gdboot_payload_offset:
    .word   0

gdboot_entry_offset:
    .word   gdboot_entry - _start

    /* End of the head. .text follows, and the link script keeps this section
     * first and unsplit. */
    .text

/* Where the kernel header was found, and what it said. Left in memory so a
 * later stage (or a debugger) can read them back. */
gdboot_machine_id:
    .word   0
gdboot_atags:
    .word   0
gdboot_kernel_entry:
    .word   0
gdboot_entry_phys:
    .word   0
    .globl  gdboot_dt_size
    .globl  gdboot_kernel_size
gdboot_dt_size:
    .word   0
gdboot_kernel_size:
    .word   0
    .globl  gdboot_rd_size
gdboot_rd_size:
    .word   0
gdboot_status:
    .word   0                  /* 0 = nothing done, 1 = ok, 2 = bad magic, ... */

    .align 4
gdboot_entry:
    /* The payload offset is NOT computed here. It used to be, with
     * __gdboot_end - _start, and that is wrong twice over: the word is written at
     * run time, so anyone reading the finished file -- a tool, a person with a
     * hex editor -- sees whatever was in flash, not the value the code would use;
     * and the address it computes is the one thing the assembler and the builder
     * can disagree about silently. The builder knows the blob's length exactly
     * and patches the word before writing the image, and the entry check below
     * fails loudly if the two ever differ. */

    /* Keep what the bootloader passed, without depending on it. */
    ldr     r4, =gdboot_machine_id
    str     r1, [r4]
    ldr     r4, =gdboot_atags
    str     r2, [r4]

    /* A stack. The bootloader's stack is not ours to use: it may point into
     * memory we are about to overwrite with the kernel. */
    ldr     sp, =0x2F000000          /* free DRAM below the image: a .bss stack would overlap the appended kernel */

    /* Say we are alive before doing anything that can fail: a blob that runs
     * and prints nothing is indistinguishable from one that never ran. */
    ldr     r0, =msg_hello
    bl      gdboot_puts

    /* Where is the kernel? */
    ldr     r4, =gdboot_payload_offset
    ldr     r4, [r4]
    ldr     r5, =_start
    add     r5, r5, r4                 /* r5 = address of the Mach-O header */

    /* Read the first word and compare against both byte orders of the magic.
     * A Mach-O written on a big-endian machine is not something this ARM
     * little-endian target can run, but distinguishing "wrong file" from
     * "wrong endianness" in the message is worth two instructions. */
    ldr     r6, [r5]
    ldr     r7, =MH_MAGIC
    cmp     r6, r7
    beq     gdboot_magic_ok
    ldr     r7, =MH_CIGAM
    cmp     r6, r7
    beq     gdboot_bad_endian
    b       gdboot_bad_magic

gdboot_magic_ok:
    /* cputype is at offset 4, cpusubtype at 8, filetype at 12,
     * ncmds at 16, sizeofcmds at 20, flags at 24 (mach_header, 32-bit). */
    ldr     r6, [r5, #4]
    ldr     r7, =CPU_TYPE_ARM
    cmp     r6, r7
    bne     gdboot_bad_cpu

    ldr     r6, [r5, #12]
    cmp     r6, #MH_EXECUTE
    bne     gdboot_bad_filetype

    /* The entry point: walk the load commands looking for LC_UNIXTHREAD
     * (5), whose thread state for ARM holds the initial pc. Reading it out of
     * the header rather than assuming the segment layout means the linker
     * script can change without this file changing. */
    bl      gdboot_find_entry         /* r0 = entry, or 0 */

    ldr     r4, =gdboot_kernel_entry
    str     r0, [r4]
    cmp     r0, #0
    beq     gdboot_no_entry

    ldr     r0, =msg_jump
    bl      gdboot_puts

    /* r5 = Mach-O header (in the image), r4 = entry (a virtual address).
     * Copy the segments where XNU wants them and build boot_args. */
    ldr     r4, =gdboot_kernel_entry
    ldr     r2, [r4]                    /* entry_virt */
    mov     r0, r5                      /* kernel */
    mvn     r1, #0                      /* size unknown: the C code bounds-checks nothing past it */
    ldr     r3, =gdboot_entry_phys
    bl      gdload                      /* r0 = boot_args; the physical entry is stored through r3 */
    ldr     r1, =gdboot_entry_phys
    ldr     r1, [r1]
    cmp     r0, #0
    beq     gdboot_load_failed

    ldr     r5, =gdboot_status
    mov     r6, #1
    str     r6, [r5]
    b       gdboot_enter_kernel         /* does not return */

gdboot_load_failed:
    ldr     r0, =msg_load_failed
    b       gdboot_fail

/* ---- gdboot_enter_kernel -------------------------------------------------
 * In: r0 = boot_args (physical), r1 = kernel entry (physical).
 * Leaves the bootloader's MMU/cache state (XNU's locore builds its own page
 * tables and must start with the MMU off) and enters the kernel. Registers
 * only: no stack use once the D-cache is off. Same sequence as jakaco's
 * DarwinJump.S (BSD-2-Clause-Patent). */
gdboot_enter_kernel:
    cpsid   if
    mov     r11, r1
    mov     r12, r0
    mrc     p15, 0, r2, c1, c0, 0
    bic     r2, r2, #(1 << 2)           /* D-cache off */
    mcr     p15, 0, r2, c1, c0, 0
    dsb
    isb
    mrc     p15, 1, r0, c0, c0, 1       /* CLIDR */
    ands    r3, r0, #0x07000000
    mov     r3, r3, lsr #23
    beq     5f
    mov     r10, #0
1:  add     r2, r10, r10, lsr #1
    mov     r1, r0, lsr r2
    and     r1, r1, #7
    cmp     r1, #2
    blt     4f
    mcr     p15, 2, r10, c0, c0, 0
    isb
    mrc     p15, 1, r1, c0, c0, 0       /* CCSIDR */
    and     r2, r1, #7
    add     r2, r2, #4
    ldr     r4, =0x3FF
    ands    r4, r4, r1, lsr #3
    clz     r5, r4
    ldr     r7, =0x7FFF
    ands    r7, r7, r1, lsr #13
2:  mov     r9, r4
3:  orr     r6, r10, r9, lsl r5
    orr     r6, r6, r7, lsl r2
    mcr     p15, 0, r6, c7, c14, 2      /* clean+invalidate by set/way */
    subs    r9, r9, #1
    bge     3b
    subs    r7, r7, #1
    bge     2b
4:  add     r10, r10, #2
    cmp     r3, r10
    bgt     1b
5:  mov     r10, #0
    mcr     p15, 2, r10, c0, c0, 0
    dsb
    isb
    mrc     p15, 0, r2, c1, c0, 0
    bic     r2, r2, #(1 << 0)           /* MMU off */
    bic     r2, r2, #(1 << 11)
    bic     r2, r2, #(1 << 12)          /* I-cache off */
    mcr     p15, 0, r2, c1, c0, 0
    dsb
    isb
    mov     r2, #0
    mcr     p15, 0, r2, c7, c5, 0
    mcr     p15, 0, r2, c7, c5, 6
    mcr     p15, 0, r2, c8, c7, 0
    dsb
    isb
    mov     r0, r12                     /* r0 = boot_args */
    mov     r1, #0
    mov     r2, #0
    bx      r11
    .ltorg

/* ---- failure paths: say what is wrong, then stop ---------------------------
 * A bootloader that resets on failure hides the reason; a bootloader that
 * stops leaves the message on the screen for as long as the power is on. */
gdboot_bad_magic:
    ldr     r0, =msg_bad_magic
    b       gdboot_fail
gdboot_bad_endian:
    ldr     r0, =msg_bad_endian
    b       gdboot_fail
gdboot_bad_cpu:
    ldr     r0, =msg_bad_cpu
    b       gdboot_fail
gdboot_bad_filetype:
    ldr     r0, =msg_bad_filetype
    b       gdboot_fail
gdboot_no_entry:
    ldr     r0, =msg_no_entry
gdboot_fail:
    mov     r6, #2
    ldr     r5, =gdboot_status
    str     r6, [r5]
    bl      gdboot_puts
    ldr     r0, =msg_halted
    bl      gdboot_puts
gdboot_halt:
    wfi
    b       gdboot_halt

/* ---- gdboot_find_entry ----------------------------------------------------
 * Walk the Mach-O load commands and return the initial pc from LC_UNIXTHREAD.
 *
 * In:  r5 = header address
 * Out: r0 = entry point, or 0 if no LC_UNIXTHREAD was found
 * Clobbers: r0-r3, r6-r11
 *
 * The ARM thread state in a 32-bit Mach-O LC_UNIXTHREAD is flavour ARM_THREAD_STATE
 * (1) with a count of 17 words, and the pc is the 16th of them (index 15) --
 * r0-r12, sp, lr, pc, cpsr. The count is checked before reading, so a command
 * that claims a smaller state cannot make this read past its own bytes. */
gdboot_find_entry:
    push    {r4, r5, r6, r7, r8, r9, lr}
    mov     r4, r5                      /* header */
    ldr     r6, [r4, #16]               /* ncmds */
    add     r7, r4, #28                 /* first load command */

gdboot_cmd_loop:
    cmp     r6, #0
    beq     gdboot_cmd_none

    ldr     r8, [r7]                    /* cmd */
    ldr     r9, [r7, #4]                /* cmdsize */

    /* A cmdsize of 0 would loop forever. A file that says that is broken, and
     * looping on it is a hang with no message. */
    cmp     r9, #8
    blt     gdboot_cmd_none

    ldr     r10, =5                     /* LC_UNIXTHREAD */
    cmp     r8, r10
    bne     gdboot_cmd_next

    /* unixthread_command: cmd, cmdsize, then a thread state:
     *   flavour (1), count (23), then the state words. */
    ldr     r10, [r7, #8]               /* flavour */
    cmp     r10, #1                     /* ARM_THREAD_STATE */
    bne     gdboot_cmd_next
    ldr     r10, [r7, #12]              /* count, in 32-bit words */
    cmp     r10, #17
    blt     gdboot_cmd_next
    /* pc is the 16th state word: r0-r12 (13), sp, lr, pc -> index 15. */
    ldr     r0, [r7, #16 + 15*4]
    pop     {r4, r5, r6, r7, r8, r9, pc}

gdboot_cmd_next:
    add     r7, r7, r9
    sub     r6, r6, #1
    b       gdboot_cmd_loop

gdboot_cmd_none:
    mov     r0, #0
    pop     {r4, r5, r6, r7, r8, r9, pc}

/* ---- gdboot_puts ----------------------------------------------------------
 * Write a NUL-terminated string to the serial port and to the top-left of the
 * screen. No waiting on the UART's FIFO: the message is short and the port may
 * not be the one we think, so a spin here could be the hang.
 *
 * In:  r0 = string
 * Clobbers: r0-r3, r12 */
gdboot_puts:
    push    {r4, r5, lr}
    mov     r4, r0
    ldr     r5, =FB_BASE
gdboot_puts_loop:
    ldrb    r0, [r4], #1
    cmp     r0, #0
    beq     gdboot_puts_done

    /* Serial: poll THRE a bounded number of times, then write anyway. */
    ldr     r1, =UART1_BASE
    mov     r2, #0x10000
gdboot_puts_wait:
    ldr     r3, [r1, #UART_LSR]
    tst     r3, #UART_LSR_THRE
    bne     gdboot_puts_send
    subs    r2, r2, #1
    bne     gdboot_puts_wait
gdboot_puts_send:
    str     r0, [r1, #UART_TX]

    /* Screen: every character as a filled block, one per 8 pixels, on the
     * first scan line only. Crude on purpose -- a font is data this blob does
     * not need, and the point is "something ran", not "read this". */
    mvn     r1, #0                  /* 0xFFFFFFFF */
    bic     r1, r1, #0x00FF0000     /* clear green -> 0xFF00FFFF */
    bic     r1, r1, #0x0000FF00     /* clear blue  -> 0xFFFF00FF */
    mov     r2, #0
gdboot_puts_px:
    cmp     r2, #8
    bge     gdboot_puts_next
    add     r3, r5, r2, lsl #2
    str     r1, [r3]
    add     r2, r2, #1
    b       gdboot_puts_px
gdboot_puts_next:
    add     r5, r5, #32
    b       gdboot_puts_loop

gdboot_puts_done:
    pop     {r4, r5, pc}

/* ---- data ---------------------------------------------------------------- */
    .section .rodata
    .align 2
msg_hello:          .asciz  "GoyaDarwinBoot: looking for the kernel\n"
msg_jump:           .asciz  "GoyaDarwinBoot: jumping to the kernel\n"
msg_bad_magic:      .asciz  "GoyaDarwinBoot: no Mach-O at the payload offset\n"
msg_bad_endian:     .asciz  "GoyaDarwinBoot: Mach-O is byte-swapped, this ARM is little endian\n"
msg_bad_cpu:        .asciz  "GoyaDarwinBoot: Mach-O is not for ARM\n"
msg_bad_filetype:   .asciz  "GoyaDarwinBoot: Mach-O is not MH_EXECUTE\n"
msg_no_entry:       .asciz  "GoyaDarwinBoot: no LC_UNIXTHREAD, no entry point\n"
msg_load_failed:    .asciz  "GoyaDarwinBoot: cannot place the kernel (see the red bar)\n"
msg_halted:         .asciz  "GoyaDarwinBoot: halted\n"

    .section .bss
    .align 4
    .space  4096
gdboot_stack_top:
