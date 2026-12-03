/* Platform expert link script: this image becomes the kernel of a boot.img.
 *
 * Layout, and why each part is where it is:
 *   . = 0x10008000   the load address the bootloader uses for the kernel
 *   .text first      the 8 exception vectors must be the first 32 bytes, so
 *                    start.S puts them at the top of .text
 *   .data            read-write data, copied by the linker into the image
 *   .bss             stacks and globals, zeroed by _start (boot/start.S)
 *
 * ENTRY(_start) is the kernel entry point, not offset 0: the vectors and the
 * entry are two different things in an ARM kernel image.
 *
 * The image is linked at 0x10008000. If this bootloader loads it at the start
 * of DRAM instead, the CPU executes whatever byte 0 is -- which looks exactly
 * like a bootloader refusing the kernel. tools/make_bootimg.py therefore also
 * copies the first 4 KiB of the kernel to 0x10000000, as the image's
 * `second`: same code, other address. */
/* The load address comes from the linker: -Wl,--defsym,PE_LOAD_ADDR=0x30000800
 * links the image to run where U-Boot actually puts it. Default is the
 * Samsung bootloader's address. */
ENTRY(_start)
SECTIONS
{
    . = DEFINED(PE_LOAD_ADDR) ? PE_LOAD_ADDR : 0x10008000;

    .text : {
        /* The link address, as a symbol: pe_main compares it with the address
         * it actually runs at, which is the only honest test of "was this
         * image loaded where it was built to run". */
        pe_link_addr = .;
        /* The vector table is reached by the hardware, not by a call: keep it
         * whatever the linker thinks about references. */
        KEEP(*(.text.pe_vectors))
        *(.text*)
        *(.rodata*)
    }

    .data : { *(.data*) }

    .bss : {
        __bss_start = .;
        *(.bss*)
        *(COMMON)
        . = ALIGN(8);
        __bss_end = .;
    }

    /* A duplicate of the entry page, placed at 0x10000000. It is NOT in the
     * binary: tools/make_bootimg.py builds it from the first 4 KiB of the
     * kernel image, so there is exactly one copy of the code in the source
     * and in the flash layout. Keeping it in the binary instead would shift
     * every following byte by a page and force the PE to run from an offset. */

    /DISCARD/ : { *(.ARM.exidx*) *(.ARM.attributes) *(.comment) }
}
