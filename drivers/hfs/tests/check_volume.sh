#!/bin/sh
# Read back what make_hfs wrote, without trusting it: check the signature, the
# version, the block size, the fork extents and the bitmap, byte by byte.
set -e
BIN=${1:-./make_hfs_host}
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
IMG=$T/v.hfs
"$BIN" "$IMG" 8
[ -f "$IMG" ] || { echo "FAIL: no image written"; exit 1; }
SIZE=$(wc -c < "$IMG")
[ "$SIZE" -eq 8388608 ] || { echo "FAIL: size $SIZE, expected 8388608"; exit 1; }

# Signature and version at offset 1024.
SIG=$(dd if="$IMG" bs=1 skip=1024 count=2 2>/dev/null | od -An -tx1 | tr -d ' \n')
[ "$SIG" = "482b" ] || { echo "FAIL: signature $SIG, expected 482b (H+)"; exit 1; }
VER=$(dd if="$IMG" bs=1 skip=1026 count=2 2>/dev/null | od -An -tx1 | tr -d ' \n')
[ "$VER" = "0004" ] || { echo "FAIL: version $VER, expected 0004"; exit 1; }

# Allocation block size at 1024+40.
BS=$(dd if="$IMG" bs=1 skip=1064 count=4 2>/dev/null | od -An -tx1 | tr -d ' \n')
[ "$BS" = "00001000" ] || { echo "FAIL: block size $BS, expected 00001000"; exit 1; }

# totalBlocks at 1024+44: 8 MiB / 4 KiB = 2048 = 0x800.
TB=$(dd if="$IMG" bs=1 skip=1068 count=4 2>/dev/null | od -An -tx1 | tr -d ' \n')
[ "$TB" = "00000800" ] || { echo "FAIL: totalBlocks $TB, expected 00000800"; exit 1; }

# The catalog fork's first extent: the fork starts at 1024+272, its extent[0]
# starts 16 bytes in, so the start block is at 1024+288.
CS=$(dd if="$IMG" bs=1 skip=$((1024+288)) count=4 2>/dev/null | od -An -tx1 | tr -d ' \n')
[ "$CS" = "00000001" ] || { echo "FAIL: catalog start $CS, expected 00000001"; exit 1; }

# The allocation bitmap's first byte: blocks 0..3 marked used.
BM=$(dd if="$IMG" bs=1 skip=$((3*4096)) count=1 2>/dev/null | od -An -tx1 | tr -d ' \n')
[ "$BM" = "f0" ] || { echo "FAIL: bitmap $BM, expected f0"; exit 1; }

echo "check_volume: OK (signature, version, block size, total blocks, catalog extent, bitmap)"
