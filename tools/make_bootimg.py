"""Make an Android boot.img (header v0) around the platform expert kernel.

Why a script and not a shell pipeline: the header has a fixed little-endian
layout, the kernel has to be padded to a page, and every size has to agree
with what is inside the file. Doing that in Python here means it can be
checked byte for byte, and it runs on the CI runner where nothing is
installed on the developer's machine.

Usage:
    python tools/make_bootimg.py --kernel pe-pxa986/pe.bin \
        --ramdisk ramdisk.cpio.gz --cmdline "console=ttyS2,115200" \
        --out boot.img

The header (boot_img_hdr_v0, 1632 bytes: 8 + 10*4 + 16 + 512 + 32 + 1024):
    magic           8   "ANDROID!"
    kernel_size     4
    kernel_addr     4   physical load address of the kernel
    ramdisk_size    4
    ramdisk_addr    4
    second_size     4
    second_addr     4
    tags_addr       4
    page_size       4   2048 on this device
    header_version  4   0
    os_version      4
    name            16
    cmdline         512
    id              32  SHA-1 over the sizes and the payloads, zero-padded
    extra_cmdline   1024
    (The v0 header is 1632 bytes; the page padding after it is what the
    bootloader skips, so the kernel starts at 2048.)

The kernel is placed right after the header, padded to page_size; the ramdisk
follows, padded the same way. That is what `fastboot flash boot` and TWRP
both expect.
"""

import argparse
import hashlib
import os
import struct
import sys

PAGE = 2048
HEADER_MAGIC = b"ANDROID!"

# Where the kernel, the ramdisk and the tags go on a PXA986 (T110):
# DRAM starts at 0x00000000 on this SoC, the kernel at 0x10008000, the
# ramdisk above it and the ATAGs at the classic ARM address.
KERNEL_ADDR = 0x10008000
# ... except that U-Boot's `fastboot boot` on this tablet loads at 0x30000000 + 2048,
# measured on the device (notes/u-boot-verdict.md): a 1420-byte test image declared
# 0x30000800 and ran. So an image meant for U-Boot has to say 0x30000800, and the
# kernel inside it has to be linked there. Both addresses are real; which one is
# right depends on the bootloader, not on us.
UBOOT_KERNEL_ADDR = 0x30000800
RAMDISK_ADDR = 0x11000000
TAGS_ADDR = 0x10000100
SECOND_ADDR = 0x10F00000

# SM-T113 (goyavewifi, Spreadtrum SC8830) DRAM starts at 0x80000000.
T113_KERNEL_ADDR = 0x80008000
T113_RAMDISK_ADDR = 0x81000000
T113_TAGS_ADDR = 0x80000100
T113_SECOND_ADDR = 0x80F00000

# Android's own encoding of "Android 4.2.2" in os_version; unused by the
# bootloader on this device but kept non-zero so the header looks normal.
OS_VERSION = (4 << 25) | (2 << 18) | (2 << 11)


def pad(data, page=PAGE):
    """Pad to a page boundary the way mkbootimg does: zeros, at least to the
    next page (a payload that is already page-aligned gets a whole page)."""
    n = len(data)
    rem = n % page
    return data + b"\x00" * (page - rem if rem else page)


def bootimg_id(kernel, ramdisk, second, kernel_addr=KERNEL_ADDR,
               ramdisk_addr=RAMDISK_ADDR, second_addr=SECOND_ADDR,
               tags_addr=TAGS_ADDR, page=PAGE):
    """The 32-byte id field: SHA-1 of the three sizes, their addresses and the
    payloads, as mkbootimg does it."""
    sha = hashlib.sha1()
    sha.update(struct.pack("<10I", len(kernel), kernel_addr, len(ramdisk),
                           ramdisk_addr, len(second), second_addr, tags_addr,
                           page, 0, OS_VERSION))
    for blob in (kernel, ramdisk, second):
        sha.update(blob)
    return sha.digest()


def build(kernel, ramdisk=b"", second=b"", cmdline="", name="", page=PAGE,
          kernel_addr=KERNEL_ADDR, ramdisk_addr=RAMDISK_ADDR,
          second_addr=SECOND_ADDR, tags_addr=TAGS_ADDR, blank_cmdline=False,
          os_version=OS_VERSION):
    if not kernel:
        raise ValueError("empty kernel")
    if len(cmdline.encode()) >= 512:
        raise ValueError("cmdline longer than 511 bytes")
    if len(name.encode()) >= 16:
        raise ValueError("name longer than 15 bytes")

    hdr = bytearray()
    hdr += HEADER_MAGIC
    hdr += struct.pack("<I", len(kernel))
    hdr += struct.pack("<I", kernel_addr)
    hdr += struct.pack("<I", len(ramdisk))
    hdr += struct.pack("<I", ramdisk_addr)
    hdr += struct.pack("<I", len(second))
    hdr += struct.pack("<I", second_addr)
    hdr += struct.pack("<I", tags_addr)
    hdr += struct.pack("<I", page)
    hdr += struct.pack("<I", 0)                 # header_version
    hdr += struct.pack("<I", os_version)
    hdr += name.encode().ljust(16, b"\x00")
    hdr += cmdline.encode().ljust(512, b"\x00")
    # mkbootimg zero-pads the id to 32 bytes (a SHA-1 is 20)
    hdr += bootimg_id(kernel, ramdisk, second, kernel_addr, ramdisk_addr,
                      second_addr, tags_addr, page).ljust(32, b"\x00")
    hdr += b"\x00" * 1024                       # extra_cmdline
    assert len(hdr) == 1632, len(hdr)

    out = bytes(hdr)
    out = pad(out, page)
    out += pad(kernel, page)
    out += pad(ramdisk, page)
    out += pad(second, page)
    return out


def build_stock(kernel, cmdline="", name="", page=PAGE,
                kernel_addr=KERNEL_ADDR, ramdisk_addr=RAMDISK_ADDR,
                second_addr=SECOND_ADDR, tags_addr=TAGS_ADDR):
    """A boot.img with exactly the header the tablet's own image has.

    The stock SM-T110 image (T110XXUANI7) has an empty name, an empty cmdline
    and os_version 0: the header is 0x00 from offset 48 to offset 576, then the
    id at 576-607, and zero after it. A bootloader that reads the header as a
    C string stops at the first zero byte; if it also expects the tail to be
    zero, any text we add is a reason to refuse the image. So this writes
    nothing there at all -- and takes no ramdisk -- which leaves our image with
    the same shape as the one this bootloader is known to accept.
    """
    return build(kernel, b"", b"", "", "", page, kernel_addr, ramdisk_addr,
                 second_addr, tags_addr, os_version=0)


def build_recovery(kernel, ramdisk=b"", cmdline="", name="recovery", page=PAGE,
                   kernel_addr=KERNEL_ADDR, ramdisk_addr=RAMDISK_ADDR,
                   second_addr=SECOND_ADDR, tags_addr=TAGS_ADDR,
                   os_version=OS_VERSION):
    """A recovery.img: the same v0 header as a boot.img, with the field Android
    uses to tell the two apart set to "recovery".

    The Android bootloader looks at `name` to decide whether an image is a boot
    or a recovery one, so a recovery flashed as `boot` boots as a boot image and
    never reaches the recovery path. Everything else -- header layout, page
    padding, the id -- is identical, which is why this is a thin wrapper and not
    a second format.
    """
    return build(kernel, ramdisk, b"", cmdline, name, page, kernel_addr,
                 ramdisk_addr, second_addr, tags_addr, os_version=os_version)


def parse(img, page_size=None):
    """Read a boot.img back into a dict. Used by the tests and by the CI to
    prove the file it produced can be read again.

    page_size overrides the page stored in the header: a stock image from an
    older Samsung release sometimes carries a page as a power of two, and the
    header's own value is the one a bootloader uses -- but a tool that reads
    someone else's image wants to try the sizes this generation uses."""
    if img[:8] != HEADER_MAGIC:
        raise ValueError("not a boot.img: bad magic")
    (ksize, kaddr, rsize, raddr, ssize, saddr, tags, page,
     hver, osver) = struct.unpack("<10I", img[8:48])
    if page_size:
        page = page_size
    name = img[48:64].rstrip(b"\x00").decode(errors="replace")
    cmdline = img[64:576].rstrip(b"\x00").decode(errors="replace")
    ident = img[576:608]

    off = page
    kernel = img[off:off + ksize]
    off += ((ksize + page - 1) // page) * page if ksize else page
    ramdisk = img[off:off + rsize]
    off += ((rsize + page - 1) // page) * page if rsize else page
    second = img[off:off + ssize]

    return {
        "kernel_size": ksize, "kernel_addr": kaddr,
        "ramdisk_size": rsize, "ramdisk_addr": raddr,
        "second_size": ssize, "second_addr": saddr,
        "tags_addr": tags, "page_size": page,
        "header_version": hver, "os_version": osver,
        "name": name, "cmdline": cmdline, "id": ident,
        "kernel": kernel, "ramdisk": ramdisk, "second": second,
        "size": len(img),
    }


def main(argv=None):
    ap = argparse.ArgumentParser(description="build an Android boot.img")
    ap.add_argument("--kernel", required=True, help="raw kernel image (pe.bin)")
    ap.add_argument("--ramdisk", default=None, help="ramdisk (cpio.gz), optional")
    ap.add_argument("--second", default=None, help="second stage, optional")
    ap.add_argument("--cmdline", default="", help="kernel command line")
    ap.add_argument("--name", default="pxa986-pe", help="image name (15 chars max)")
    ap.add_argument("--out", required=True, help="output boot.img")
    ap.add_argument("--target", choices=("t110", "t113"), default="t110",
                    help="target tablet: t110 (goyawifi PXA986) or t113 (goyavewifi SC8830)")
    ap.add_argument("--uboot", action="store_true",
                    help="declare the kernel at 0x30000800, where U-Boot's "
                         "fastboot boot loads it (0x10008000 is Samsung's S-Boot)")
    ap.add_argument("--recovery", action="store_true",
                    help="write a recovery.img: same header, name field 'recovery'")
    ap.add_argument("--check", action="store_true",
                    help="read the image back and print what is inside")
    args = ap.parse_args(argv)

    kernel = open(args.kernel, "rb").read()
    ramdisk = open(args.ramdisk, "rb").read() if args.ramdisk else b""
    second = open(args.second, "rb").read() if args.second else b""

    if args.target == "t113":
        kaddr = T113_KERNEL_ADDR
        raddr = T113_RAMDISK_ADDR
        saddr = T113_SECOND_ADDR
        taddr = T113_TAGS_ADDR
    else:
        kaddr = UBOOT_KERNEL_ADDR if args.uboot else KERNEL_ADDR
        raddr = RAMDISK_ADDR
        saddr = SECOND_ADDR
        taddr = TAGS_ADDR
    try:
        if args.recovery:
            img = build_recovery(kernel, ramdisk, args.cmdline,
                                 args.name if args.name != "pxa986-pe" else "recovery",
                                 kernel_addr=kaddr, ramdisk_addr=raddr,
                                 second_addr=saddr, tags_addr=taddr)
        else:
            img = build(kernel, ramdisk, second, args.cmdline, args.name,
                        kernel_addr=kaddr, ramdisk_addr=raddr,
                        second_addr=saddr, tags_addr=taddr)
    except ValueError as e:
        print("ERROR:", e, file=sys.stderr)
        return 1

    with open(args.out, "wb") as f:
        f.write(img)

    print("boot.img: %d bytes (%d pages of %d)" % (len(img), len(img) // PAGE, PAGE))
    print("  kernel  %6d bytes at 0x%08x" % (len(kernel), kaddr))
    if ramdisk:
        print("  ramdisk %6d bytes at 0x%08x" % (len(ramdisk), RAMDISK_ADDR))
    if second:
        print("  second  %6d bytes at 0x%08x" % (len(second), SECOND_ADDR))
    print("  cmdline %r" % args.cmdline)

    if args.check:
        info = parse(img)
        assert info["kernel"] == kernel, "kernel does not read back"
        assert info["ramdisk"] == ramdisk, "ramdisk does not read back"
        # Whatever address was asked for, and not a fixed one: this is what the
        # --uboot run caught, a check that passed by reading the wrong constant.
        assert info["kernel_addr"] == kaddr, (info["kernel_addr"], kaddr)
        assert info["cmdline"] == args.cmdline
        print("  read back: OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
