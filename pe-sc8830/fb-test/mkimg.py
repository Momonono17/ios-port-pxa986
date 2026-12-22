#!/usr/bin/env python3
"""Wrap a raw binary in an Android boot image (v0 header, 2048-byte pages)."""
import struct, sys
kernel = open(sys.argv[1], 'rb').read()
out = sys.argv[2]
PAGE = 2048
hdr = b'ANDROID!'
hdr += struct.pack('<10I',
    len(kernel), 0x30000800,      # kernel size, load address
    0, 0x11000000,                # ramdisk size, address
    0, 0x10F00000,                # second stage size, address
    0x10000100, PAGE,             # tags address, page size
    0, 0)                         # unused, id
hdr += b'\0' * 16                 # id[8] padding for v0 layout
hdr = hdr.ljust(PAGE, b"\0")
pad = lambda b: b + b'\0' * ((PAGE - len(b) % PAGE) % PAGE)
open(out, 'wb').write(hdr + pad(kernel))
print('wrote', out, len(hdr) + len(pad(kernel)), 'bytes')
