#!/bin/sh
# Dump this tablet's partition table over adb, without a terminal on the device.
#
# Two ways in, both using adb only:
#
#   A. adb root + adb shell (needs a rooted boot or TWRP):
#         adb root
#         adb shell dd if=/dev/block/mmcblk0 of=/sdcard/table-orig.bin bs=512 count=34
#         adb pull /sdcard/table-orig.bin
#
#   B. adb root + adb exec-out (nothing written to the device):
#         adb exec-out dd if=/dev/block/mmcblk0 bs=512 count=34 > table-orig.bin
#
# This script does B, then the same for the whole first megabyte (a bigger
# safety net: 2048 sectors), and prints what it got.
#
# The tablet must be in TWRP (adb works there out of the box) or in Android with
# adb root. Nothing here writes to the device.
set -e

OUT=${1:-table-orig.bin}
FULL=${2:-table-first-mb.bin}

echo "== adb devices"
adb devices

echo "== reading the first 34 sectors (GPT header + entries, or MBR)"
adb exec-out dd if=/dev/block/mmcblk0 bs=512 count=34 2>/dev/null > "$OUT"
ls -l "$OUT"

echo "== reading the first megabyte, as a safety net"
adb exec-out dd if=/dev/block/mmcblk0 bs=512 count=2048 2>/dev/null > "$FULL"
ls -l "$FULL"

echo
echo "Both files are on this computer. Nothing was written to the tablet."
echo "Next: python3 tools/partition.py $OUT"
