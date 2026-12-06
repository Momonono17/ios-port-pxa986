#!/usr/bin/env python3
"""Build the first Darwin userland program for this kernel: a static armv7
Mach-O that opens /dev/console, writes one line and parks.

Why a generator and not a C file: there is no armv7-apple-darwin toolchain on
the build machine (nor here), and an init for this step needs three things
only -- a Mach-O executable header, one __TEXT segment and an LC_UNIXTHREAD
entry point. Encoding nine instructions and the two load commands directly
keeps the binary checkable byte for byte, the same way tools/make_bootimg.py
builds the boot header without Android tools.

The kernel side is already in the tree:
  - gdboot puts the ramdisk in /chosen/memory-map/RAMDisk (goyadarwinboot);
  - IOKitBSDInit turns that property into /dev/md0 (mdevadd);
  - `rd=md0` makes it the root device (IOFindBSDRoot);
  - hfs_mountroot() mounts it and load_init_program() execs /sbin/launchd.
This tool only makes that /sbin/launchd.

Usage:
    python tools/userland/mkinit.py --out userland/init/launchd
    python tools/userland/mkinit.py --out /tmp/launchd --check
"""

import argparse
import struct
import sys

CPU_TYPE_ARM = 12
CPU_SUBTYPE_ARM_V7 = 9
MH_MAGIC = 0xFEEDFACE
MH_EXECUTE = 2
MH_NOUNDEFS = 0x1

LC_SEGMENT = 0x1
LC_UNIXTHREAD = 0x5
ARM_THREAD_STATE = 1
ARM_THREAD_STATE_COUNT = 17          # r0-r12, sp, lr, pc, cpsr

VMADDR = 0x1000
HEADER_SIZE = 28
SEG_CMD_SIZE = 56
THREAD_CMD_SIZE = 8 + 8 + 4 * ARM_THREAD_STATE_COUNT

MSG = b"goyad: userland init running\n"
MSG2 = b"goyad: console open failed, fd 1 written\n"
CONSOLE = b"/dev/console\0"

SYS_EXIT, SYS_WRITE, SYS_OPEN = 1, 4, 5


def arm_mov_imm(rd, imm):
    """MOV rd, #imm (8-bit immediate, no rotation needed here)."""
    if not 0 <= imm <= 0xFF:
        raise ValueError("immediate %d does not fit MOV" % imm)
    return 0xE3A00000 | (rd << 12) | imm


def arm_mov_reg(rd, rm):
    """MOV rd, rm."""
    return 0xE1A00000 | (rd << 12) | rm


def arm_ldr_literal(rd, imm):
    """LDR rd, [pc, #imm]."""
    if not 0 <= imm <= 0xFFF:
        raise ValueError("literal offset %d does not fit" % imm)
    return 0xE59F0000 | (rd << 12) | imm


def arm_svc(number):
    """SVC #number -- Darwin ARM takes the syscall number in r12."""
    return 0xEF000000 | (number & 0xFFFFFF)


def arm_b_self():
    return 0xEAFFFFFE


def code_image():
    """The program, laid out so the literal pool sits right after the branch.

    code+0x00  ldr r0, path      code+0x2c  mov r0, #1
    code+0x04  mov r1, #1        code+0x30  ldr r1, msg2
    code+0x08  mov r2, #0        code+0x34  mov r2, #len2
    code+0x0c  mov r12, #5       code+0x38  mov r12, #4
    code+0x10  svc               code+0x3c  svc
    code+0x14  mov r4, r0        code+0x40  b .
    code+0x18  mov r0, r4        code+0x44  .word path
    code+0x1c  ldr r1, msg       code+0x48  .word msg
    code+0x20  mov r2, #len      code+0x4c  .word msg2
    code+0x24  mov r12, #4
    code+0x28  svc
    """
    path_off, msg_off, msg2_off = 0x50, 0x60, 0x80
    words = [
        arm_ldr_literal(0, 0x44 - 0x08),          # r0 = &path
        arm_mov_imm(1, 1),                        # O_WRONLY
        arm_mov_imm(2, 0),
        arm_mov_imm(12, SYS_OPEN),
        arm_svc(0x80),
        arm_mov_reg(4, 0),                        # fd
        arm_mov_reg(0, 4),
        arm_ldr_literal(1, 0x48 - 0x24),          # r1 = &msg
        arm_mov_imm(2, len(MSG)),
        arm_mov_imm(12, SYS_WRITE),
        arm_svc(0x80),
        arm_mov_imm(0, 1),                        # fd 1 as well
        arm_ldr_literal(1, 0x4c - 0x38),          # r1 = &msg2
        arm_mov_imm(2, len(MSG2)),
        arm_mov_imm(12, SYS_WRITE),
        arm_svc(0x80),
        arm_b_self(),
    ]
    if len(words) != 0x44 // 4:
        raise SystemExit("error: layout drifted: %d words" % len(words))
    body = b"".join(struct.pack("<I", w) for w in words)
    return body, path_off, msg_off, msg2_off


def build():
    words, path_off, msg_off, msg2_off = code_image()
    base = VMADDR + HEADER_SIZE + SEG_CMD_SIZE + THREAD_CMD_SIZE   # code VA
    path_at, msg_at, msg2_at = base + path_off, base + msg_off, base + msg2_off
    if path_off != len(words) + 12:
        raise SystemExit("error: strings at 0x%x, literals end 0x%x"
                         % (path_off, len(words) + 12))

    literals = struct.pack("<3I", path_at, msg_at, msg2_at)
    strings = CONSOLE + b"\0" * (-len(CONSOLE) % 4)
    strings += MSG + b"\0" * (-len(MSG) % 4)
    strings += MSG2
    block = words + literals + strings
    total = HEADER_SIZE + SEG_CMD_SIZE + THREAD_CMD_SIZE + len(block)

    body = bytearray(HEADER_SIZE + SEG_CMD_SIZE + THREAD_CMD_SIZE)

    # Header: two load commands, no undefined symbols, executable.
    struct.pack_into("<7I", body, 0, MH_MAGIC, CPU_TYPE_ARM, CPU_SUBTYPE_ARM_V7,
                     MH_EXECUTE, 2, SEG_CMD_SIZE + THREAD_CMD_SIZE, MH_NOUNDEFS)

    # LC_SEGMENT __TEXT: the whole file is mapped at VMADDR, rx.
    struct.pack_into("<2I16s8I", body, HEADER_SIZE, LC_SEGMENT, SEG_CMD_SIZE,
                     b"__TEXT\0\0\0\0\0\0\0\0\0\0",
                     VMADDR, 0x1000, 0, total, 7, 5, 0, 0)

    # LC_UNIXTHREAD: r0-r12 = 0, sp = 0 (the kernel sets the real one),
    # lr = 0, pc = entry, cpsr = user mode ARM.
    entry = base
    struct.pack_into("<2I2I17I", body, HEADER_SIZE + SEG_CMD_SIZE,
                     LC_UNIXTHREAD, THREAD_CMD_SIZE,
                     ARM_THREAD_STATE, ARM_THREAD_STATE_COUNT,
                     *([0] * 13), 0, 0, entry, 0x10)

    out = bytes(body) + block
    if len(out) != total:
        raise SystemExit("error: built %d bytes, expected %d" % (len(out), total))
    # The literal pool holds absolute VAs: check them against this layout.
    lit = HEADER_SIZE + SEG_CMD_SIZE + THREAD_CMD_SIZE + len(words)
    got = struct.unpack_from("<3I", out, lit)
    want = (path_at, msg_at, msg2_at)
    if got != want:
        raise SystemExit("error: literals %r, expected %r" % (got, want))
    return out


def parse(data):
    """Read the binary back: this is what the kernel will look at."""
    if len(data) < HEADER_SIZE:
        raise SystemExit("error: %d bytes, too short for a Mach-O" % len(data))
    magic, cputype, cpusubtype, filetype, ncmds, sizeofcmds, flags = \
        struct.unpack_from("<7I", data, 0)
    if magic != MH_MAGIC:
        raise SystemExit("error: magic 0x%08x, not a little-endian Mach-O" % magic)
    if (cputype, filetype) != (CPU_TYPE_ARM, MH_EXECUTE):
        raise SystemExit("error: cputype %d filetype %d, not ARM executable"
                         % (cputype, filetype))
    off = HEADER_SIZE
    text = None
    thread = None
    for _ in range(ncmds):
        cmd, size = struct.unpack_from("<2I", data, off)
        if cmd == LC_SEGMENT:
            name, vmaddr, vmsize, fileoff, filesize, _maxprot, initprot, _ns, _fl = \
                struct.unpack_from("<16s8I", data, off + 8)
            if name.rstrip(b"\0") == b"__TEXT":
                text = (vmaddr, vmsize, fileoff, filesize, initprot)
        elif cmd == LC_UNIXTHREAD:
            flavor, count = struct.unpack_from("<2I", data, off + 8)
            state = struct.unpack_from("<17I", data, off + 16)
            if flavor != ARM_THREAD_STATE or count != ARM_THREAD_STATE_COUNT:
                raise SystemExit("error: thread flavor %d count %d" % (flavor, count))
            thread = state
        off += size
    if text is None:
        raise SystemExit("error: no __TEXT segment")
    if thread is None:
        raise SystemExit("error: no LC_UNIXTHREAD, no entry point")
    vmaddr, vmsize, fileoff, filesize, initprot = text
    pc = thread[15]
    if not (vmaddr <= pc < vmaddr + vmsize):
        raise SystemExit("error: entry 0x%08x outside __TEXT [0x%08x,0x%08x)"
                         % (pc, vmaddr, vmaddr + vmsize))
    if fileoff + filesize > len(data):
        raise SystemExit("error: segment reads %d bytes, file has %d"
                         % (fileoff + filesize, len(data)))
    if not initprot & 0x4:
        raise SystemExit("error: __TEXT is not executable (prot 0x%x)" % initprot)
    return {"entry": pc, "vmaddr": vmaddr, "vmsize": vmsize,
            "filesize": filesize, "flags": flags,
            "cpusubtype": cpusubtype}


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--out", required=True, help="Mach-O to write (launchd)")
    ap.add_argument("--check", action="store_true", help="read the file back")
    args = ap.parse_args(argv)

    data = build()
    with open(args.out, "wb") as f:
        f.write(data)
    print("%s: %d bytes" % (args.out, len(data)))
    if args.check:
        info = parse(open(args.out, "rb").read())
        print("  entry 0x%08x, __TEXT at 0x%08x (%d bytes), cpusubtype %d"
              % (info["entry"], info["vmaddr"], info["filesize"], info["cpusubtype"]))
        print("  read back: OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
