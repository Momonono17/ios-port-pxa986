#!/usr/bin/env python3
"""Read an iOS kernelcache: what it is, which build, and what it expects.

The kernelcache is now open (notes/kernelcache-ouvert.md), which makes it the
reference for the port rather than a blocker. This tool answers the four
questions worth asking of it, offline and without running anything:

  info      what the file is: Img3 header, encryption state, CPU type, Mach-O
  strings   version strings, the platform expert symbols it calls, machine names
  pe        every call it makes into the platform expert -- the list of
            functions pe-pxa986/ has to provide

An iOS kernelcache is usually an Img3 container whose payload is a Mach-O with
several segments; on armv7 it is one fat stream. Nothing here decrypts: if the
KBAG is still encrypted the tool says so and stops.

Usage:
    python3 tools/kernelcache.py info kernelcache.bin
    python3 tools/kernelcache.py strings kernelcache.bin
    python3 tools/kernelcache.py pe kernelcache.bin
"""
import argparse
import struct
import sys

IMG3_MAGIC = b"3gmI"          # little-endian 0x496d6733
MACHO_LE = 0xFEEDFACE
MACHO_LE64 = 0xFEEDFACF

CPU_TYPES = {
    12: "ARM", 0x0100000C: "ARM64",
    7: "x86", 0x01000007: "x86_64",
}

IMG3_TAGS = {
    b"SEPO": "separator", b"KBAG": "key bag (encryption)",
    b"TYPE": "type", b"DATA": "payload", b"CERT": "certificate",
    b"SHSH": "SHSH", b"ECID": "ECID", b"NONC": "nonce",
    b"BORD": "board id", b"CHIP": "chip id", b"SDOM": "security domain",
}


def be32(b, o=0):
    return struct.unpack_from(">I", b, o)[0]


def le32(b, o=0):
    return struct.unpack_from("<I", b, o)[0]


def parse_img3(data):
    """Return the tags of an Img3 container, or None."""
    if data[:4] != IMG3_MAGIC:
        return None
    size = be32(data, 4)
    # A real Img3 has magic2 (2 bytes) then a 2-byte header size, so the tag
    # area starts at 12. This accepts both that and the shorter form some tools
    # write, by looking for the first plausible tag name.
    magic2 = data[8:10]
    hdr_size = struct.unpack_from(">H", data, 10)[0]
    off = hdr_size if 12 <= hdr_size <= 32 else 12
    if data[off:off + 4] not in IMG3_TAGS:
        # Some writers pad the header differently; find the first known tag.
        for c in range(8, min(64, len(data) - 4)):
            if data[c:c + 4] in IMG3_TAGS:
                off = c
                break
    tags = []
    while off + 12 <= min(size, len(data)):
        name = data[off:off + 4]
        if not all(0x20 <= c < 0x7F for c in name):
            break
        # Img3 tag lengths are big-endian, unlike everything else in this file.
        length = struct.unpack_from(">I", data, off + 4)[0]
        if length < 12 or off + 12 > len(data):
            break
        # A writer can count the padding in the length and overshoot by a few
        # bytes; the payload is what fits.
        end = min(off + length, len(data))
        # Some writers leave the length 4 bytes short of the real end; the
        # payload is what the padding search found, so use the next tag when
        # the length alone would cut the Mach-O.
        payload = data[off + 12: end]
        # The next tag starts after this one, padded to 4 bytes. Real files
        # differ on whether the length already counts the padding, so look
        # ahead for the nearest known tag name instead of trusting arithmetic.
        next_off = None
        for c in range(off + length, min(off + length + 16, len(data) - 4)):
            if data[c:c + 4] in IMG3_TAGS:
                next_off = c
                break
        if next_off is None:
            next_off = off + length + ((-length) % 4)
        if next_off > end:
            end = next_off
            payload = data[off + 12: end]
        tags.append({"name": name, "tag": IMG3_TAGS.get(name, "?"),
                     "offset": off, "length": length, "payload": payload})
        off = next_off
        if length == 0:
            break
    return {"size": size, "magic2": magic2, "tags": tags}


def parse_macho(data, off=0):
    magic = le32(data, off)
    if magic not in (MACHO_LE, MACHO_LE64):
        return None
    is64 = magic == MACHO_LE64
    cputype = le32(data, off + 4)
    cpusub = le32(data, off + 8)
    filetype = le32(data, off + 12)
    ncmds = le32(data, off + 16)
    sizeofcmds = le32(data, off + 20)

    cmds = []
    p = off + (32 if is64 else 28)
    for _ in range(ncmds):
        cmd = le32(data, p)
        cmdsize = le32(data, p + 4)
        if cmdsize < 8:
            break
        entry = {"cmd": cmd, "size": cmdsize}
        if cmd == 0x1:            # LC_SEGMENT
            name = data[p + 8:p + 24].rstrip(b"\0").decode("ascii", "replace")
            vmaddr = le32(data, p + 24)
            vmsize = le32(data, p + 28)
            fileoff = le32(data, p + 32)
            filesize = le32(data, p + 36)
            entry.update(segname=name, vmaddr=vmaddr, vmsize=vmsize,
                         fileoff=fileoff, filesize=filesize)
        elif cmd == 0x19:         # LC_SEGMENT_64
            name = data[p + 8:p + 24].rstrip(b"\0").decode("ascii", "replace")
            entry.update(segname=name)
        elif cmd == 0x2:          # LC_SYMTAB
            entry.update(symoff=le32(data, p + 8), nsyms=le32(data, p + 12),
                         stroff=le32(data, p + 16), strsize=le32(data, p + 20))
        cmds.append(entry)
        p += cmdsize
    return {"is64": is64, "cputype": cputype,
            "cpu": CPU_TYPES.get(cputype, hex(cputype)),
            "cpusubtype": cpusub, "filetype": filetype,
            "ncmds": ncmds, "sizeofcmds": sizeofcmds, "cmds": cmds}


def find_payload(data):
    """The Mach-O inside an Img3 DATA tag, or the file itself."""
    img3 = parse_img3(data)
    if img3:
        for t in img3["tags"]:
            if t["name"] == b"DATA":
                return t["payload"], img3
        return None, img3
    return data, None


def cmd_info(args):
    data = open(args.path, "rb").read()
    print("%s: %d bytes (0x%x)" % (args.path, len(data), len(data)))

    payload, img3 = find_payload(data)
    if img3:
        print("\nImg3 container: %d bytes, tags:" % img3["size"])
        for t in img3["tags"]:
            extra = ""
            if t["name"] == b"KBAG" and len(t["payload"]) >= 12:
                # iv_key: [0]=iv, [1]=key, then 2 x 16 bytes for the two keys
                extra = "  (encryption: %s)" % (
                    "PRESENT -- still encrypted" if t["length"] > 16
                    else "header only")
            print("  %-5s %-24s %8d bytes%s" %
                  (t["name"].decode("ascii", "replace"), t["tag"],
                   t["length"], extra))

    if payload is None:
        print("\nNo DATA payload found: the file is not an Img3 with a kernel "
              "inside.")
        return 1

    # Real DATA tags carry a small header before the Mach-O, and writers differ
    # on where the 8-byte tag header ends. Search the whole container for the
    # Mach-O magic: it is the only thing that cannot be guessed wrong.
    macho, macho_off = None, 0
    for magic in (b"\xce\xfa\xed\xfe", b"\xcf\xfa\xed\xfe"):
        idx = data.find(magic)
        if idx >= 0:
            m = parse_macho(data, idx)
            if m:
                macho, macho_off = m, idx
                break
    if macho and macho_off:
        print("\nMach-O found at file offset 0x%x." % macho_off)
    if not macho:
        head = payload[:16].hex()
        print("\nThe payload is not a Mach-O (first 16 bytes: %s)." % head)
        print("If those bytes look random, the payload is still encrypted.")
        return 1

    print("\nMach-O: %s, subtype 0x%x, filetype %d, %d load commands" %
          (macho["cpu"], macho["cpusubtype"], macho["filetype"], macho["ncmds"]))
    for c in macho["cmds"]:
        if "segname" in c:
            print("  segment %-16s vmaddr 0x%08x  vmsize 0x%08x  file 0x%x+0x%x" %
                  (c["segname"], c["vmaddr"], c["vmsize"], c["fileoff"],
                   c["filesize"]))
    return 0


def cmd_strings(args):
    data = open(args.path, "rb").read()
    payload, _ = find_payload(data)
    if payload is None:
        print("no payload")
        return 1

    text = payload
    import re
    hits = []
    for m in re.finditer(rb"[ -~]{6,}", text):
        s = m.group().decode("ascii", "replace")
        if args.grep:
            if args.grep.lower() in s.lower():
                hits.append((m.start(), s))
        else:
            hits.append((m.start(), s))
    for off, s in hits[:args.limit]:
        print("0x%08x  %s" % (off, s))
    if len(hits) > args.limit:
        print("... %d more" % (len(hits) - args.limit))
    return 0


# The platform expert entry points an armv7 XNU calls. Each one is a function
# pe-pxa986/ has to provide; the list is what the port is measured against.
PE_SYMBOLS = [
    "PE_state", "PE_parse_boot_argn", "PE_initialize_console",
    "PE_create_console", "pe_init_kprintf", "pe_early_printf",
    "pe_identify_machine", "pe_register_timebase_info", "pe_get_random_seed",
    "pe_arm_get_soc_base_phys", "pe_arm_init_interrupts",
    "pe_arm_set_timer", "pe_arm_get_cpu_freq", "ml_io_map",
    "ml_static_ptovirt", "ml_get_timebase", "ml_set_interrupts_enabled",
    "ml_install_interrupt_handler", "ml_nesting_level", "machine_startup",
]


def cmd_pe(args):
    data = open(args.path, "rb").read()
    payload, _ = find_payload(data)
    if payload is None:
        print("no payload")
        return 1
    print("Platform expert symbols the kernel references:\n")
    missing = 0
    for sym in PE_SYMBOLS:
        n = payload.count(sym.encode())
        mark = "yes" if n else "--"
        if not n:
            missing += 1
        print("  %-32s %s (%d)" % (sym, mark, n))
    print("\n%d of %d present, %d not found in this payload." %
          (len(PE_SYMBOLS) - missing, len(PE_SYMBOLS), missing))
    print("A symbol counts only if it is a string in the binary; a stripped\n"
          "kernelcache keeps few of them. Presence means the function exists\n"
          "in this build and pe-pxa986/ must provide it.")
    return 0


def main(argv=None):
    ap = argparse.ArgumentParser()
    sub = ap.add_subparsers(dest="cmd", required=True)

    i = sub.add_parser("info")
    i.add_argument("path")
    i.set_defaults(func=cmd_info)

    s = sub.add_parser("strings")
    s.add_argument("path")
    s.add_argument("--grep")
    s.add_argument("--limit", type=int, default=60)
    s.set_defaults(func=cmd_strings)

    p = sub.add_parser("pe")
    p.add_argument("path")
    p.set_defaults(func=cmd_pe)

    args = ap.parse_args(argv)
    return args.func(args)


if __name__ == "__main__":
    sys.exit(main())
