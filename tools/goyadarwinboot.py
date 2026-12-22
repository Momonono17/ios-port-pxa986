"""Assemble GoyaDarwinBoot, append a kernel to it, and wrap the result in a
boot.img.

Three things are done here rather than by hand, because all three are places
where a byte can silently go wrong:

  * the blob is assembled and its payload offset is read back from the ELF
    symbol table, so the value the bootloader uses is the one the assembler
    produced -- not a number copied into a second file;
  * the kernel is checked before it is appended: a Mach-O, for ARM, executable.
    A blob that carries the wrong file boots into a hang that looks like broken
    hardware, and the tablet says nothing;
  * the boot.img header is written by tools/make_bootimg.py, which reads its own
    header back afterwards.

Usage:
    python tools/goyadarwinboot.py --kernel out/mach_kernel.release.pxa988 \\
        --out test/boot-gdboot.img [--load-addr 0x30000800] [--make LOAD_ADDR=...]

The assembly step needs an ARM assembler (`arm-none-eabi-as`, or a cross gcc
with `-c`). It is not on a plain Windows box; run it in CI, or point --as at
one.
"""

import argparse
import os
import re
import shutil
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
SRC = os.path.join(ROOT, "goyadarwinboot")

# The Mach-O constants this loader cares about, named once.
MH_MAGIC = 0xFEEDFACE
MH_CIGAM = 0xCEFAEDFE
CPU_TYPE_ARM = 12
MH_EXECUTE = 2
LC_UNIXTHREAD = 5
ARM_THREAD_STATE = 1

# Where the loader reads the payload offset from: byte 0 is the branch, 4 the
# identity string, 12 the word. Fixed by the file format in start.S.
PAYLOAD_OFFSET_AT = 12  # 4 (branch) + 8 (identity)


def find_assembler(explicit=None):
    """An ARM assembler, or a cross gcc that can act as one."""
    if explicit:
        return explicit
    for name in ("arm-none-eabi-as", "arm-linux-gnueabi-as", "arm-linux-gnueabihf-as"):
        path = shutil.which(name)
        if path:
            return path
    for name in ("arm-none-eabi-gcc", "arm-linux-gnueabi-gcc"):
        path = shutil.which(name)
        if path:
            return path + " -c -x assembler-with-cpp"
    return None


def assemble(assembler, load_addr, outdir, target="t110"):
    """Assemble and link the blob; return the raw binary and its symbols.

    The link is done with the same tools the assembler came from, so a cross gcc
    installation is used end to end rather than mixed with the host's linker.
    """
    os.makedirs(outdir, exist_ok=True)
    obj = os.path.join(outdir, "start.o")
    elf = os.path.join(outdir, "gdboot.elf")
    raw = os.path.join(outdir, "gdboot.bin")

    mcpu = "-mcpu=cortex-a7" if target == "t113" else "-mcpu=cortex-a9"
    as_cmd = assembler.split() + [mcpu, "-mfloat-abi=soft",
                                  "-o", obj, os.path.join(SRC, "start.S")]
    run(as_cmd)

    # ld and objcopy next to the assembler: arm-none-eabi-as sits beside
    # arm-none-eabi-ld, and a cross gcc knows its own tools.
    ld, objcopy, nm = sibling_tools(assembler)
    # The second half (gdload.c) places the Mach-O segments and builds boot_args.
    cc = ld[: -len("ld")] + "gcc"
    cobj = os.path.join(outdir, "gdload.o")
    root = os.environ.get("GD_ROOT")        # e.g. GD_ROOT=disk0s2 boots the SD card
    defs = ['-DGD_ROOT="%s"' % root] if root else []
    if target == "t113":
        defs.append("-DTARGET_T113=1")
    run([cc, "-c", "-Os", "-marm"] + defs + [ mcpu, "-mfloat-abi=soft",
         "-ffreestanding", "-fno-builtin", "-fno-pic", "-fno-stack-protector",
         "-fno-tree-loop-distribute-patterns", "-fno-unwind-tables",
         "-fno-asynchronous-unwind-tables", "-std=gnu99",
         "-o", cobj, os.path.join(SRC, "gdload.c")])
    run([ld, "-T", os.path.join(SRC, "gdboot.ld"), "-nostdlib", "-static",
         "--build-id=none", "--defsym=LOAD_ADDR=%s" % load_addr,
         "-o", elf, obj, cobj])
    run([objcopy, "-O", "binary", elf, raw])

    syms = {}
    for line in subprocess.run([nm, elf], capture_output=True, text=True,
                               check=True).stdout.splitlines():
        parts = line.split()
        if len(parts) == 3:
            syms[parts[2]] = int(parts[0], 16)
    for needed in ("_start", "gdboot_payload_offset", "__gdboot_end",
                   "gdboot_entry", "gdboot_kernel_entry"):
        if needed not in syms:
            raise SystemExit("error: %s is not in the assembled blob" % needed)

    with open(raw, "rb") as f:
        blob = f.read()
    return blob, syms


def sibling_tools(assembler):
    """ld, objcopy and nm that belong to the same toolchain as the assembler."""
    first = assembler.split()[0]
    if first.endswith("-as"):
        prefix = first[: -len("as")]
        return prefix + "ld", prefix + "objcopy", prefix + "nm"
    if first.endswith("-gcc"):
        prefix = first[: -len("gcc")]
        return prefix + "ld", prefix + "objcopy", prefix + "nm"
    return "ld", "objcopy", "nm"


def run(cmd):
    p = subprocess.run(cmd, capture_output=True, text=True)
    if p.returncode != 0:
        raise SystemExit("error: %s\n%s" % (" ".join(cmd), p.stderr.strip()))


def check_kernel(data):
    """Refuse anything that is not a Mach-O for ARM.

    The same checks the bootloader makes, done here as well so a bad kernel is
    caught on the build machine and not as a magenta screen on the tablet.
    """
    if len(data) < 28:
        raise SystemExit("error: the kernel is %d bytes, too short for a Mach-O header"
                         % len(data))
    magic, cputype, cpusubtype, filetype, ncmds, sizeofcmds, flags = struct.unpack(
        "<7I", data[:28])
    if magic == MH_CIGAM:
        raise SystemExit("error: the kernel is a byte-swapped Mach-O (big endian)")
    if magic != MH_MAGIC:
        raise SystemExit("error: the kernel does not start with the Mach-O magic "
                         "(0x%08x); is it the right file?" % magic)
    if cputype != CPU_TYPE_ARM:
        raise SystemExit("error: the kernel's cputype is %d, not ARM (12)" % cputype)
    if filetype != MH_EXECUTE:
        raise SystemExit("error: the kernel's filetype is %d, not MH_EXECUTE (2)"
                         % filetype)

    # The entry point, read the same way the bootloader reads it. If this finds
    # nothing, the bootloader would stop with "no LC_UNIXTHREAD": better to say
    # so now.
    entry = None
    off = 28
    for _ in range(ncmds):
        if off + 8 > len(data):
            break
        cmd, cmdsize = struct.unpack("<2I", data[off:off + 8])
        if cmdsize < 8:
            break
        if cmd == LC_UNIXTHREAD:
            flavour, count = struct.unpack("<2I", data[off + 8:off + 16])
            if flavour == ARM_THREAD_STATE and count >= 17:
                entry = struct.unpack("<I", data[off + 16 + 15 * 4:off + 16 + 15 * 4 + 4])[0]
        off += cmdsize
    if entry is None:
        raise SystemExit("error: no LC_UNIXTHREAD in the kernel, so there is no entry "
                         "point to jump to")
    return entry


DEFAULT_CMDLINE = "console=ttyS2,115200 rd=disk0s2 -v"


def build(kernel_path, out_path, load_addr, assembler=None, keep=None, devicetree=None, ramdisk=None, cmdline=None, target="t110"):
    with open(kernel_path, "rb") as f:
        kernel = f.read()
    entry = check_kernel(kernel)

    asm = find_assembler(assembler)
    if not asm:
        raise SystemExit(
            "error: no ARM assembler found.\n"
            "       install one (apt-get install gcc-arm-none-eabi) or pass --as.\n"
            "       Nothing was written.")

    workdir = keep or os.path.join(os.path.dirname(os.path.abspath(out_path)) or ".",
                                   "gdboot-work")
    blob, syms = assemble(asm, load_addr, workdir, target=target)

    # The payload starts where the blob ends, and that is written into the
    # offset word here rather than computed by the code at run time: the file then
    # says where the kernel is, which is what makes it checkable -- by this tool,
    # by the workflow, or by anyone reading the image with a hex editor.
    payload_off = syms["__gdboot_end"] - syms["_start"]
    if payload_off != len(blob):
        raise SystemExit("error: the payload offset (%d) is not where the blob ends (%d)"
                         % (payload_off, len(blob)))
    at = syms["gdboot_payload_offset"] - syms["_start"]
    if at + 4 > len(blob):
        raise SystemExit("error: the offset word is outside the blob")
    # And prove the word is where the loader reads it. That position is fixed by
    # the file format, not by the linker: the branch is 4 bytes, the "GDBOOT\0\0"
    # identity is 8, and the word follows at 0xc. A layout change that moves it
    # fails here rather than producing an image that stops on the tablet.
    if at != PAYLOAD_OFFSET_AT:
        raise SystemExit("error: the payload offset is at 0x%x, but the loader reads it "
                         "at 0x%x" % (at, PAYLOAD_OFFSET_AT))
    if blob[4:12] != b"GDBOOT\0\0":
        raise SystemExit("error: the GDBOOT identity is not at byte 4: %r" % blob[4:12])
    blob = blob[:at] + struct.pack("<I", payload_off) + blob[at + 4:]
    written = struct.unpack("<I", blob[at:at + 4])[0]
    if written != payload_off:
        raise SystemExit("error: the offset word reads back as %d, not %d"
                         % (written, payload_off))

    # Device tree (Apple format) right after the kernel file, padded to 4. The loader
    # finds it from two words patched into the blob: kernel file size and tree size.
    dt = b""
    if devicetree:
        with open(devicetree, "rb") as f:
            dt = f.read()
    rd = b""
    if ramdisk:
        with open(ramdisk, "rb") as f:
            rd = f.read()
    for sym, val in (("gdboot_kernel_size", len(kernel)), ("gdboot_dt_size", len(dt)),
                     ("gdboot_rd_size", len(rd))):
        o = syms[sym] - syms["_start"]
        blob = blob[:o] + struct.pack("<I", val) + blob[o + 4:]
        if struct.unpack("<I", blob[o:o + 4])[0] != val:
            raise SystemExit("error: %s did not read back" % sym)
    image = blob + kernel + b"\0" * (-len(kernel) % 4) + dt + b"\0" * (-len(dt) % 4) + rd
    with open(os.path.join(workdir, "gdboot-payload.bin"), "wb") as f:
        f.write(image)

    # The boot.img header: the loader is what the bootloader loads, so the
    # address in the header is the loader's link address.
    sys.path.insert(0, HERE)
    import make_bootimg
    extra = {}
    if target == "t113":
        extra = {
            "ramdisk_addr": make_bootimg.T113_RAMDISK_ADDR,
            "second_addr": make_bootimg.T113_SECOND_ADDR,
            "tags_addr": make_bootimg.T113_TAGS_ADDR,
        }
    img = make_bootimg.build(image, b"", b"",
                             cmdline=cmdline or DEFAULT_CMDLINE,
                             name="gdboot",
                             kernel_addr=int(load_addr, 0),
                             **extra)
    with open(out_path, "wb") as f:
        f.write(img)

    print("GoyaDarwinBoot: %d bytes, linked at %s" % (len(blob), load_addr))
    print("  payload at blob+0x%x (written into the image), kernel %d bytes"
          % (payload_off, len(kernel)))
    print("  kernel entry 0x%08x (LC_UNIXTHREAD)" % entry)
    print("  %s: %d bytes" % (out_path, len(img)))
    return len(img)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--kernel", required=True, help="Mach-O armv7 kernel to boot")
    ap.add_argument("--out", required=True, help="boot.img to write")
    ap.add_argument("--target", choices=("t110", "t113"), default="t110",
                    help="target tablet: t110 (goyawifi PXA986) or t113 (goyavewifi SC8830)")
    ap.add_argument("--load-addr", default=None,
                    help="where the bootloader loads the image (T110 U-Boot: 0x30000800, "
                         "T110 S-Boot: 0x10008000, T113: 0x80008000)")
    ap.add_argument("--as", dest="assembler", default=None,
                    help="ARM assembler to use (default: arm-none-eabi-as if found)")
    ap.add_argument("--devicetree", default=None,
                    help="Apple-format device tree (.bin) to hand to the kernel, or a .dtsi "
                         "(compiled with tools/mkdevicetree.py). Default: devicetree/goyawifi.dtsi (t110) or goyavewifi.dtsi (t113)")
    ap.add_argument("--ramdisk", default=None, help="ramdisk.dmg to hand to the kernel (rd=md0)")
    ap.add_argument("--cmdline", default=None,
                    help="kernel command line (default: %s)" % DEFAULT_CMDLINE)
    ap.add_argument("--no-devicetree", action="store_true", help="boot without a device tree")
    ap.add_argument("--keep", default=None, help="directory for the intermediate files")
    args = ap.parse_args(argv)

    load_addr = args.load_addr or ("0x80008000" if args.target == "t113" else "0x30000800")
    default_dtsi = "goyavewifi.dtsi" if args.target == "t113" else "goyawifi.dtsi"

    try:
        dt = None
        if not args.no_devicetree:
            dt = args.devicetree or os.path.join(os.path.dirname(HERE), "devicetree", default_dtsi)
            if dt.endswith(".dtsi"):
                sys.path.insert(0, HERE)
                import mkdevicetree
                root = mkdevicetree.with_chosen(mkdevicetree.parse(mkdevicetree.tokenize(open(dt).read())))
                binpath = os.path.join(args.keep or os.path.dirname(os.path.abspath(args.out)) or ".", "DeviceTree.bin")
                os.makedirs(os.path.dirname(binpath), exist_ok=True)
                open(binpath, "wb").write(mkdevicetree.emit(root))
                dt = binpath
        build(args.kernel, args.out, load_addr, args.assembler, args.keep, dt,
              args.ramdisk, args.cmdline, target=args.target)
    except SystemExit:
        raise
    return 0


if __name__ == "__main__":
    sys.exit(main())
