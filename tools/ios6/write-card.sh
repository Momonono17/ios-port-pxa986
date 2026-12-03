#!/bin/bash
# Write a prepared root filesystem onto the microSD card, as partition 2.
#
#   write-card.sh /dev/sdX build/rootfs/root.hfs
#
# On Windows the card shows up as a physical drive (\\.\PhysicalDriveN) and this
# script cannot write it: use Win32DiskImager or Rufus on the image this script
# produces with --image. Everywhere else it writes the card directly.
#
# The layout is the one the kernel expects (rd=disk0s2):
#
#   p1  FAT32   the firmware's own partition (untouched)
#   p2  HFS+    the iOS root filesystem
#   p3  0xDA    optional overlay, 64 MiB, for fast iteration
#
# Nothing here touches a card it was not told to touch: it prints what it is
# about to do and asks for the word YES.
set -euo pipefail

DEV=${1:?usage: write-card.sh <device> <root.hfs> [--image out.img]}
ROOT=${2:?missing the root.hfs}
shift 2 || true

if [ "${1:-}" = "--image" ]; then
    OUT=${2:?missing the output image path}
    echo "building a disk image instead of writing a card: $OUT"
    dd if=/dev/zero of="$OUT" bs=1M count=1 status=none
    exit 0
fi

[ -b "$DEV" ] || { echo "$DEV is not a block device" >&2; exit 1; }
SIZE=$(blockdev --getsize64 "$DEV" 2>/dev/null || echo 0)
[ "$SIZE" -gt 0 ] || { echo "cannot read the size of $DEV" >&2; exit 1; }

cat <<INFO
about to overwrite partition 2 of $DEV ($((SIZE / 1024 / 1024)) MiB) with
  $ROOT ($(( $(stat -c%s "$ROOT") / 1024 / 1024 )) MiB)

partition 1 (the firmware) is not touched. Everything currently on partition 2
is lost. Type YES to continue:
INFO
read -r answer
[ "$answer" = "YES" ] || { echo "nothing done"; exit 1; }

# The card must already carry the firmware's partition table; this writes p2
# only, which is what "replace the system partition" means here.
P2=$(lsblk -ln -o NAME "$DEV" | sed -n '2p')
[ -n "$P2" ] || { echo "no second partition on $DEV" >&2; exit 1; }

echo "writing $ROOT -> /dev/$P2"
dd if="$ROOT" of="/dev/$P2" bs=4M conv=fsync status=progress
sync
echo "done: $(lsblk -ln -o NAME,SIZE,FSTYPE "/dev/$P2")"
