#!/usr/bin/env python3
"""Wrap the fb-test binary in a boot.img for U-Boot's `fastboot boot`.

The load address is the one thing this script exists for. U-Boot on the
Tab 3 Lite was seen loading a fastboot image at 0x30000800 (that is
0x30000000 + the 2048-byte page, which is how fastboot computes it), while
the Samsung bootloader uses 0x10008000. Both are tried:

    python3 tools/mkfbimg.py fb.bin boot-fb.img --addr 0x30000800
    python3 tools/mkfbimg.py fb.bin boot-fb2.img --addr 0x10008000

The header is otherwise the stock one: page 2048, v0, empty name and cmdline,
no ramdisk, no second stage -- the same shape as the image the tablet's own
boot.img has.
"""
import argparse
import struct
import sys

PAGE = 2048


def build(kernel, addr):
    if not kernel:
        raise ValueError("empty kernel")
    hdr = b"ANDROID!"
    hdr += struct.pack("<10I",
                       len(kernel), addr,     # kernel size, load address
                       0, 0x11000000,         # ramdisk size, address
                       0, 0x10F00000,         # second stage size, address
                       0x10000100, PAGE,      # tags address, page size
                       0, 0)                  # header version, os version
    hdr += b"\0" * 16                         # name (empty)
    hdr += b"\0" * 512                        # cmdline (empty)
    hdr += b"\0" * 32                         # id
    hdr += b"\0" * 1024                       # extra cmdline
    assert len(hdr) == 1632, len(hdr)

    def pad(b):
        return b + b"\0" * ((PAGE - len(b) % PAGE) % PAGE)

    return pad(hdr) + pad(kernel)


def main(argv=None):
    ap = argparse.ArgumentParser()
    ap.add_argument("kernel")
    ap.add_argument("out")
    ap.add_argument("--addr", default="0x30000800")
    args = ap.parse_args(argv)

    addr = int(args.addr, 0)
    kernel = open(args.kernel, "rb").read()
    img = build(kernel, addr)
    open(args.out, "wb").write(img)
    print("wrote %s: %d bytes, kernel %d at 0x%08x"
          % (args.out, len(img), len(kernel), addr))
    return 0


if __name__ == "__main__":
    sys.exit(main())
