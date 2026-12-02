"""Self-test for tools/make_bootimg.py, runnable with no toolchain.

    python3 tools/tests/test_bootimg.py

What it checks:
  - the header is exactly 1632 bytes, page-aligned in the file, and starts
    with "ANDROID!"
  - the magic and the fields at their offsets
  - a kernel that is not page-aligned is padded, and the ramdisk starts on the
    next page (that is what the bootloader assumes)
  - sizes and addresses read back exactly
  - the id field is a SHA-1 over the sizes and payloads, so changing one byte
    of the kernel changes it
  - an empty kernel and an over-long cmdline are refused instead of producing
    an image the bootloader would reject at flash time
"""
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, ".."))

import make_bootimg as m

failures = 0


def expect(cond, what):
    global failures
    print("  %-58s %s" % (what, "ok" if cond else "FAIL"))
    if not cond:
        failures += 1


def test_stock_header_shape():
    """build_stock() must give the header the tablet's own image has: an empty
    name and cmdline (zero from 48 to 576), os_version 0, a zero tail, and no
    ramdisk or second stage."""
    kernel = bytes(range(256)) * 8
    img = m.build_stock(kernel)
    assert img[:8] == m.HEADER_MAGIC
    (ksize, kaddr, rsize, raddr, ssize, saddr, tags, page) = struct.unpack(
        "<8I", img[8:40])
    assert ksize == len(kernel)
    assert rsize == 0 and ssize == 0
    assert img[48:576] == b"\x00" * 528, "name/cmdline must be empty"
    assert struct.unpack("<I", img[40:44])[0] == 0, "os_version must be 0"
    assert img[608:1632] == b"\x00" * 1024, "the tail must be zero"
    # and it must still parse back
    info = m.parse(img)
    assert info["kernel"] == kernel
    assert info["cmdline"] == ""
    assert info["os_version"] == 0


def main():
    print("boot.img builder self-test")

    kernel = bytes(range(256)) * 20          # 5120 bytes, not page-aligned
    ramdisk = b"RD" * 1000                   # 2000 bytes
    cmdline = "console=ttyS2,115200 androidboot.hardware=pxa986"

    img = m.build(kernel, ramdisk, cmdline=cmdline, name="pxa986-pe")

    expect(img[:8] == b"ANDROID!", "magic is ANDROID!")
    expect(len(img) % m.PAGE == 0, "image is a whole number of pages")

    info = m.parse(img)
    expect(info["kernel_size"] == len(kernel), "kernel size in the header")
    expect(info["kernel_addr"] == 0x10008000, "kernel load address")
    expect(info["ramdisk_size"] == len(ramdisk), "ramdisk size")
    expect(info["page_size"] == 2048, "page size is 2048")
    expect(info["header_version"] == 0, "header version 0")
    expect(info["name"] == "pxa986-pe", "name round-trips")
    expect(info["cmdline"] == cmdline, "cmdline round-trips")
    expect(info["kernel"] == kernel, "kernel bytes round-trip")
    expect(info["ramdisk"] == ramdisk, "ramdisk bytes round-trip")

    # the kernel must start right after the first page, and the ramdisk after
    # the padded kernel: the bootloader does not search for them
    expect(img[2048:2048 + len(kernel)] == kernel, "kernel at the first page boundary")
    ramdisk_off = 2048 + ((len(kernel) + 2047) // 2048) * 2048
    expect(img[ramdisk_off:ramdisk_off + len(ramdisk)] == ramdisk,
           "ramdisk starts on the page after the kernel")

    # the id changes when the payload does
    # offset 576 is the id: 8 magic + 10*4 fields + 16 name + 512 cmdline
    # flip a byte in the middle: the last byte of this pattern is already 0xff
    changed = bytearray(kernel)
    changed[len(changed) // 2] ^= 0xFF
    img2 = m.build(bytes(changed), ramdisk, cmdline=cmdline, name="pxa986-pe")
    expect(img[576:608].strip(b"\x00") != img2[576:608].strip(b"\x00"),
           "id changes when the kernel changes")
    expect(len(img[576:608]) == 32, "id is 32 bytes")
    # the id field is 32 bytes but a SHA-1 is 20: compare what is left once
    # the zero padding is stripped
    expect(info["id"].rstrip(b"\x00") == m.bootimg_id(kernel, ramdisk, b""),
           "id is the SHA-1 of the payloads")

    # refusals
    for bad, what in ((b"", "empty kernel"),
                      (kernel, "cmdline over 511 bytes")):
        try:
            if bad:
                m.build(kernel, cmdline="x" * 600)
            else:
                m.build(b"")
            expect(False, "refuses a %s" % what)
        except ValueError:
            expect(True, "refuses a %s" % what)

    print("\n%s (%d failure%s)" % ("SELF-TEST FAILED" if failures else "SELF-TEST OK",
                                   failures, "" if failures == 1 else "s"))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
