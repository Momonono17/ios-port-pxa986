#!/usr/bin/env python3
"""Compare our boot.img with the tablet's stock boot.img, field by field.

The point is not to trust either file: it is to see the differences that a
bootloader would care about -- magic, header version, page size, kernel size
and address, the tags address, the second stage -- and to say which ones are
our assumptions.

Usage:
    python tools/deepdive.py stock-boot.img [our-boot.img]
"""
import sys
import os

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_bootimg as m


def describe(path):
    data = open(path, "rb").read()
    out = {"path": path, "size": len(data)}

    if data[:8] != m.HEADER_MAGIC:
        out["magic"] = data[:8]
        out["error"] = "no ANDROID! magic"
        return out

    try:
        info = m.parse(data, page=m.PAGE)
    except Exception as e:                      # noqa: BLE001
        info = None
        out["parse_error"] = str(e)

    # The page size is not stored in a v0 header: it is whatever makes the
    # numbers line up. Try the two sizes this generation uses and keep the one
    # whose kernel size and address make sense.
    for page in (2048, 4096):
        try:
            cand = m.parse(data, page_size=page)
        except Exception:                       # noqa: BLE001
            continue
        if cand["kernel_size"] and cand["kernel_size"] <= len(data):
            out.setdefault("page_candidates", []).append(page)
            out.setdefault("parsed", {})[page] = cand

    if info:
        out["info"] = info

    # Header zero-trim: some Samsung bootloaders read the header with string
    # functions, stop at the first 0x00 and consider the image truncated. Print
    # the last nonzero word of the 1632-byte header, and the longest run of
    # zero words before it.
    hdr = data[:1632]
    last = 0
    for off in range(0, 1632, 4):
        if any(hdr[off:off + 4]):
            last = off
    out["last_nonzero_word"] = last
    run = 0
    best = 0
    for off in range(0, last + 4, 4):
        if not any(hdr[off:off + 4]):
            run += 1
            best = max(best, run)
        else:
            run = 0
    out["longest_zero_run"] = best * 4
    out["hdr_tail"] = hdr[last:last + 4].hex() if last else ""
    return out


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 1
    stock = describe(argv[1])
    ours = describe(argv[2]) if len(argv) > 2 else describe(
        os.path.join(os.path.dirname(os.path.abspath(__file__)), "..",
                     "pe-pxa986", "boot.img"))

    print("stock :", stock["path"], stock["size"], "bytes")
    print("ours  :", ours["path"], ours["size"], "bytes")

    for d in (stock, ours):
        print("  %s: last nonzero header word at 0x%x (%s), longest zero run %d bytes"
              % (os.path.basename(d["path"]), d.get("last_nonzero_word", -1),
                 d.get("hdr_tail", ""), d.get("longest_zero_run", -1)))
        if d.get("error"):
            print("  %s: %s" % (d["path"], d["error"]))
            return 1
        for page, info in sorted(d.get("parsed", {}).items()):
            print("  %s @page %d: kernel %d @0x%08x, ramdisk %d, second %d @0x%08x,"
                  " tags 0x%08x, hdrver %d, cmdline %r"
                  % (os.path.basename(d["path"]), page,
                     info["kernel_size"], info["kernel_addr"],
                     info["ramdisk_size"], info["second_size"],
                     info["second_addr"], info["tags_addr"],
                     info["header_version"], info["cmdline"]))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
