/* GoyaDarwinBoot, second half: put the Mach-O kernel where XNU expects it.
 *
 * The first half (start.S) only found the entry point and jumped to it. That
 * point is a VIRTUAL address (0x80001000...) and the MMU is not on, so the jump
 * landed in nothing and the tablet reset at once. What XNU's locore expects
 * (osfmk/arm/locore.s, same contract as jakaco's GoyaDarwinBoot.efi):
 *   - every segment copied to physBase + (vmaddr - virtBase),
 *   - BSS zeroed, and the first L1 table (at topOfKernelData) zeroed,
 *   - r0 = physical address of a boot_args structure, MMU and caches off,
 *   - jump to the entry converted to physical.
 *
 * Freestanding C: no libc, loops written by hand (see the Makefile flags).
 */
typedef unsigned int u32;
typedef unsigned short u16;
typedef unsigned char u8;

#define VIRT_BASE   0x80000000u
#define PHYS_BASE   0x20000000u   /* 0x17300000 (jakaco, UEFI) killed the tablet under U-Boot before the first MiB was cleared: use plain DRAM, below the image at 0x30000800 */
#define MEM_END     0x40000000u   /* 1 GiB */
#define FB_BASE     0x17000000u
#define MB          0x100000u

struct boot_video { u32 v_baseAddr, v_display, v_rowBytes, v_width, v_height, v_depth; };
struct boot_args {
    u16 Revision, Version;
    u32 virtBase, physBase, memSize, topOfKernelData;
    struct boot_video Video;
    u32 machineType, deviceTreeP, deviceTreeLength;
    char CommandLine[256];
};

struct mach_header { u32 magic, cputype, cpusubtype, filetype, ncmds, sizeofcmds, flags; };
struct segment_command {
    u32 cmd, cmdsize; char segname[16];
    u32 vmaddr, vmsize, fileoff, filesize, maxprot, initprot, nsects, flags;
};

/* Patched into the image by tools/goyadarwinboot.py: the device tree (Apple format,
 * appended right after the kernel file, padded to 4) and the kernel file size. */
extern volatile u32 gdboot_dt_size;
extern volatile u32 gdboot_kernel_size;
extern volatile u32 gdboot_rd_size;      /* ramdisk, appended after the device tree */

static void zero(volatile u8 *p, u32 n) { while (n--) *p++ = 0; }
static void copy(volatile u8 *d, const u8 *s, u32 n) { while (n--) *d++ = *s++; }

/* A coloured bar on the framebuffer: stage n lights bar n. Seeing how many bars
 * are lit tells where a boot stopped, with no serial cable. */
/* GD_QUIET: no progress bars. Only a RED bar (an error) is still drawn, because it is the one
 * that says why the boot stopped. */
#ifdef GD_QUIET
#define GD_SHOW(colour) ((colour) == 0x00FF0000u)
#else
#define GD_SHOW(colour) 1
#endif
static void stage(int n, u32 colour)
{
    if (!GD_SHOW(colour)) return;
    volatile u32 *fb = (volatile u32 *)FB_BASE;
    for (u32 y = 40; y < 56; y++)
        for (u32 x = (u32)n * 40; x < (u32)n * 40 + 32; x++)
            fb[y * 1024 + x] = colour;
}

/* Progress ticks: row = 0 for clearing memory, 1 for copying; one tick per MiB.
 * If the tablet dies mid-way, the number of ticks is the address it died at. */
static void tick(int row, u32 i, u32 colour)
{
    if (!GD_SHOW(colour)) return;
    volatile u32 *fb = (volatile u32 *)FB_BASE;
    for (u32 y = 70 + (u32)row * 16; y < 78 + (u32)row * 16; y++)
        for (u32 x = i * 12; x < i * 12 + 8; x++)
            fb[y * 1024 + x] = colour;
}

#define GREEN 0x0000FF00u
#define RED   0x00FF0000u
#define BLUE  0x000000FFu

/* In: kernel = address of the Mach-O in memory, size = its size in the file,
 *     cmdline = boot-args string.
 * Out: r0 = boot_args (physical), r1 = kernel entry (physical); 0,0 on error. */

/* Returns boot_args (physical) or 0; the physical entry goes through *entry_phys.
 * (A struct return would be passed by hidden pointer in r0 and shift every argument.) */
u32 gdload(const u8 *kernel, u32 size, u32 entry_virt, u32 *entry_phys)
{
    const u32 bad = 0;
    const struct mach_header *mh = (const struct mach_header *)kernel;
    const u8 *lc = kernel + sizeof(*mh);
    u32 lo = 0xFFFFFFFFu, hi = 0, i;
#ifndef GD_ROOT
#define GD_ROOT "md0"            /* ramdisk; build with GD_ROOT=disk0s2 to boot the SD card */
#endif
    #ifndef GD_EXTRA
#define GD_EXTRA ""
#endif
static const char line[] = "-v debug=0x14e rd=" GD_ROOT " cpus=1 serial=2" GD_EXTRA;

    stage(0, GREEN);                                   /* loader C code runs */
    if (mh->magic != 0xFEEDFACEu || mh->cputype != 12) { stage(1, RED); return bad; }

    /* pass 1: extent of the segments */
    for (i = 0; i < mh->ncmds; i++) {
        const struct segment_command *sc = (const struct segment_command *)lc;
        if (sc->cmdsize < 8) { stage(1, RED); return bad; }
        if (sc->cmd == 1 && sc->vmsize) {
            if (sc->vmaddr < VIRT_BASE + 0x1000 || sc->fileoff + sc->filesize > size) { stage(1, RED); return bad; }
            if (sc->vmaddr < lo) lo = sc->vmaddr;
            if (sc->vmaddr + sc->vmsize > hi) hi = sc->vmaddr + sc->vmsize;
        }
        lc += sc->cmdsize;
    }
    if (hi == 0 || entry_virt < lo || entry_virt >= hi) { stage(1, RED); return bad; }
    stage(1, GREEN);                                   /* Mach-O understood */

    u32 pos  = (PHYS_BASE + (hi - VIRT_BASE) + 0xFFFu) & ~0xFFFu;
    u32 tree = pos;
    u32 dtsize = gdboot_dt_size;
    u32 rdsize = gdboot_rd_size;
    u32 rdphys = (tree + dtsize + 0xFFFu) & ~0xFFFu;
    u32 argsp = (rdphys + rdsize + 1023u) & ~1023u;
    u32 top  = (argsp + (u32)sizeof(struct boot_args) + MB - 1) & ~(MB - 1);

    stage(2, GREEN);                                   /* layout computed, memory not touched yet */
    {   /* one word first: if the tablet dies here, the destination is not usable RAM */
        volatile u32 *probe = (volatile u32 *)PHYS_BASE;
        *probe = 0x600DF00Du;
        stage(3, GREEN);                               /* a write to the destination survived */
        if (*probe != 0x600DF00Du) { stage(4, RED); return bad; }
        stage(4, GREEN);                               /* and reads back */
    }

    /* zero kernel region + first L1 table; this is where the kernel will live */
    for (u32 a = PHYS_BASE, n = 0; a < top + MB; a += MB, n++) {
        u32 len = (top + MB - a < MB) ? top + MB - a : MB;
        zero((volatile u8 *)a, len);
        tick(0, n, 0x00FFFF00u);                       /* yellow: one MiB cleared */
    }
    stage(5, GREEN);                                   /* memory cleared */

    lc = kernel + sizeof(*mh);
    for (i = 0; i < mh->ncmds; i++) {
        const struct segment_command *sc = (const struct segment_command *)lc;
        if (sc->cmd == 1 && sc->filesize) {
            u32 off = 0;
            while (off < sc->filesize) {
                u32 len = (sc->filesize - off < MB) ? sc->filesize - off : MB;
                copy((volatile u8 *)(PHYS_BASE + (sc->vmaddr - VIRT_BASE) + off), kernel + sc->fileoff + off, len);
                tick(1, ((sc->vmaddr - VIRT_BASE) + off) / MB, 0x0000FFFFu);   /* cyan: one MiB copied */
                off += len;
            }
        }
        lc += sc->cmdsize;
    }
    if (dtsize) {                                      /* device tree follows the kernel file */
        const u8 *dt = kernel + ((gdboot_kernel_size + 3u) & ~3u);
        copy((volatile u8 *)tree, dt, dtsize);
        if (rdsize) {
            const u8 *rd = dt + ((dtsize + 3u) & ~3u);
            u32 off = 0;
            while (off < rdsize) {
                u32 len = (rdsize - off < MB) ? rdsize - off : MB;
                copy((volatile u8 *)(rdphys + off), rd + off, len);
                tick(1, 8 + (off / MB), 0x00FF00FFu);          /* magenta: one MiB of ramdisk */
                off += len;
            }
            /* /chosen/memory-map/RAMDisk = { physical address, size }: patch the property
             * whose 32-byte name is "RAMDisk" (mkdevicetree.py leaves it zeroed). */
            volatile u8 *t = (volatile u8 *)tree;
            for (u32 o = 0; o + 44 <= dtsize; o += 4) {
                static const char nm[] = "RAMDisk";
                u32 k = 0;
                while (k < 8 && t[o + k] == (u8)nm[k]) k++;
                if (k == 8) {
                    volatile u32 *v = (volatile u32 *)(t + o + 36);   /* name[32], length[4], data */
                    v[0] = rdphys; v[1] = rdsize;
                    break;
                }
            }
        }
    }
    stage(6, GREEN);                                   /* segments copied */

    struct boot_args *a = (struct boot_args *)argsp;
    a->Revision = 1; a->Version = 2;
    a->virtBase = VIRT_BASE; a->physBase = PHYS_BASE;
    a->memSize = MEM_END - PHYS_BASE; a->topOfKernelData = top;
    a->Video.v_baseAddr = FB_BASE; a->Video.v_display = 1;
    a->Video.v_rowBytes = 4096; a->Video.v_width = 1024; a->Video.v_height = 600; a->Video.v_depth = 32;
    a->machineType = 0;
    a->deviceTreeP = dtsize ? tree - PHYS_BASE + VIRT_BASE : 0;   /* virtual, like the EFI loader */
    a->deviceTreeLength = dtsize;
    for (i = 0; i < sizeof(line); i++) a->CommandLine[i] = line[i];
    stage(7, BLUE);                                    /* about to enter the kernel */

    *entry_phys = PHYS_BASE + (entry_virt - VIRT_BASE);
    return argsp;
}
