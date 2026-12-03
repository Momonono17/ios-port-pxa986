#!/usr/bin/env python3
"""Read a partition table dump and describe it, then build a hybrid GPT.

Two jobs, both offline -- nothing here touches a device.

  read    print what is in the dump (MBR, EBR chain, GPT header and entries)
  hybrid  build a GPT that a Samsung S-Boot can still boot from

Why hybrid: S-Boot reads MBR/EBR. A pure GPT hides the partitions it looks for
and the tablet stops booting -- including TWRP, so there is no way back. A
hybrid GPT keeps a protective MBR in front of the same layout, so S-Boot sees
what it expects while the GPT describes the new layout.

Usage:
    python3 tools/partition.py read table-orig.bin
    python3 tools/partition.py hybrid --layout layout.json -o gpt.img
"""
import argparse
import binascii
import json
import struct
import sys

SECTOR = 512

MBR_PART_TYPES = {
    0x00: "empty", 0x05: "extended (CHS)", 0x0F: "extended (LBA)",
    0x83: "Linux", 0x8E: "Linux LVM", 0xEE: "GPT protective",
    0xC0: "Android boot/recovery", 0xC1: "Android system",
    0xC2: "Android userdata", 0xC3: "Android cache",
    0xC4: "Android misc", 0xC5: "Android recovery (alt)",
    0xC6: "Android radio", 0xC7: "Android boot",
}


def le32(b, o):
    return struct.unpack_from("<I", b, o)[0]


def le64(b, o):
    return struct.unpack_from("<Q", b, o)[0]


def read_mbr(data, base_sector=0, depth=0, out=None):
    """Walk the MBR and its EBR chain."""
    if out is None:
        out = []
    if len(data) < 512:
        return out
    if data[510:512] != b"\x55\xaa":
        return out

    for i in range(4):
        e = 446 + i * 16
        status = data[e]
        ptype = data[e + 4]
        lba = le32(data, e + 8)
        count = le32(data, e + 12)
        if ptype == 0 or count == 0:
            continue
        out.append({
            "kind": "MBR" if depth == 0 else "EBR",
            "index": i + 1,
            "status": "bootable" if status == 0x80 else "",
            "type": ptype,
            "type_name": MBR_PART_TYPES.get(ptype, "unknown"),
            "start": base_sector + lba,
            "sectors": count,
            "bytes": count * SECTOR,
        })
        # Extended partition: follow the EBR chain.
        if ptype in (0x05, 0x0F) and depth < 8:
            ebr_lba = base_sector + lba
            # The caller passes only the first 34 sectors; an EBR is read from
            # the dump when it is inside it.
            off = ebr_lba * SECTOR
            if off + 512 <= len(data):
                read_mbr(data[off:off + 512], ebr_lba, depth + 1, out)
    return out


def read_gpt(data):
    """Parse a GPT header and its entries, if present."""
    hdr = data[SECTOR:SECTOR + 92]
    if len(hdr) < 92 or hdr[:8] != b"EFI PART":
        return None
    rev = le32(hdr, 8)
    hdr_size = le32(hdr, 12)
    entries_lba = le64(hdr, 72)
    num = le32(hdr, 80)
    entry_size = le32(hdr, 84)
    crc = le32(hdr, 16)

    check = bytearray(hdr[:hdr_size])
    check[16:20] = b"\0\0\0\0"
    crc_ok = binascii.crc32(bytes(check)) & 0xFFFFFFFF == crc

    parts = []
    off = entries_lba * SECTOR
    for i in range(min(num, 128)):
        e = data[off + i * entry_size: off + (i + 1) * entry_size]
        if len(e) < 128:
            break
        if e[:16] == b"\0" * 16:
            continue
        first = le64(e, 32)
        last = le64(e, 40)
        if last < first:
            continue
        name = e[56:128].decode("utf-16-le", "replace").rstrip("\0")
        parts.append({
            "index": i + 1, "name": name, "start": first,
            "sectors": last - first + 1, "bytes": (last - first + 1) * SECTOR,
            "type_guid": e[:16].hex(),
        })
    return {"revision": rev, "header_size": hdr_size, "entries_lba": entries_lba,
            "num_entries": num, "entry_size": entry_size, "crc_ok": crc_ok,
            "entries_crc": le32(hdr, 88), "partitions": parts}


def cmd_read(args):
    data = open(args.dump, "rb").read()
    print("%s: %d bytes" % (args.dump, len(data)))

    mbr = read_mbr(data)
    if not mbr:
        print("No MBR signature at 510 (0x55AA): not a partitioned disk, or "
              "the dump is not the first sector.")
    else:
        print("\nMBR / EBR chain:")
        print("  %-5s %-6s %-10s %-14s %-14s %s" %
              ("#", "kind", "type", "start", "sectors", "size"))
        for p in mbr:
            print("  %-5d %-6s 0x%02x %-6s %-14d %-14d %.1f MiB" %
                  (p["index"], p["kind"], p["type"], p["type_name"],
                   p["start"], p["sectors"], p["bytes"] / 1048576.0))

    gpt = read_gpt(data)
    if gpt:
        print("\nGPT header: revision %d.%d, %d entries of %d bytes at LBA %d, "
              "CRC %s" % ((gpt["revision"] >> 16) & 0xFFFF,
                          gpt["revision"] & 0xFFFF, gpt["num_entries"],
                          gpt["entry_size"], gpt["entries_lba"],
                          "OK" if gpt["crc_ok"] else "WRONG"))
        print("  %-5s %-24s %-14s %-14s %s" %
              ("#", "name", "start", "sectors", "size"))
        for p in gpt["partitions"]:
            print("  %-5d %-24s %-14d %-14d %.1f MiB" %
                  (p["index"], p["name"], p["start"], p["sectors"],
                   p["bytes"] / 1048576.0))
    else:
        print("\nNo GPT header at LBA 1.")

    if args.json:
        out = {"mbr": mbr, "gpt": gpt}
        open(args.json, "w").write(json.dumps(out, indent=2))
        print("\nwrote %s" % args.json)
    return 0


def build_gpt(entries, total_sectors, disk_guid=b"\x11" * 16):
    """Build a primary GPT: protective MBR, header, entries, backup."""
    raise NotImplementedError(
        "The hybrid GPT writer is written once the real table is known: the "
        "partition layout has to preserve every partition S-Boot reads "
        "byte for byte. Run 'read' first.")


def main(argv=None):
    ap = argparse.ArgumentParser()
    sub = ap.add_subparsers(dest="cmd", required=True)

    r = sub.add_parser("read", help="describe a table dump")
    r.add_argument("dump")
    r.add_argument("--json")
    r.set_defaults(func=cmd_read)

    h = sub.add_parser("hybrid", help="build a hybrid GPT (needs a layout)")
    h.add_argument("--layout", required=True)
    h.add_argument("-o", "--out", required=True)
    h.set_defaults(func=lambda a: build_gpt(a.layout, 0))

    args = ap.parse_args(argv)
    return args.func(args)


if __name__ == "__main__":
    sys.exit(main())
