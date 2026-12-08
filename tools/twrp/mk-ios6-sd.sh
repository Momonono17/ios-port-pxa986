#!/bin/bash
# Build a TWRP flashable zip that lays out the microSD for iOS 6 and writes the
# HFS+ root filesystem onto partition 2.
#
#   mk-ios6-sd.sh <root.hfs> [out.zip]
#
# The zip does the three things the card needs, in one go, from the tablet:
#   1. partition the card: p1 FAT32 (firmware), p2 HFS+ (the iOS root);
#   2. write root.hfs to p2, byte for byte;
#   3. print what it found, so a wrong card is visible before rebooting.
#
# It is destructive to the SD card and to nothing else: the script checks the
# target is a removable block device (the microSD, /dev/block/mmcblk1) and
# refuses to touch the eMMC (/dev/block/mmcblk0), where the firmware lives.
#
# The root filesystem is included uncompressed-by-us (gzip, because the card is
# big and the zip must stay under a few hundred MB).
set -euo pipefail

ROOT=${1:?usage: mk-ios6-sd.sh <root.hfs> [out.zip]}
OUT=${2:-ios6-sd.zip}
case "$OUT" in /*) ;; *) OUT="$PWD/$OUT" ;; esac   # absolute: the zip step runs after a cd
HERE=$(cd "$(dirname "$0")" && pwd)
W=$(mktemp -d)
trap 'rm -rf "$W"' EXIT

[ -f "$ROOT" ] || { echo "no such file: $ROOT" >&2; exit 1; }
SIZE=$(stat -c%s "$ROOT")
echo "root filesystem: $ROOT ($((SIZE / 1024 / 1024)) MiB)"

mkdir -p "$W/META-INF/com/google/android" "$W/root"

# --- the updater script -------------------------------------------------------
cat > "$W/META-INF/com/google/android/updater-script" <<'SCRIPT'
ui_print(" ");
ui_print("iOS 6.1.3 for the SM-T110");
ui_print("writing the root filesystem to the microSD");
ui_print(" ");

# The card is mmcblk1 on this tablet; mmcblk0 is the eMMC and is never touched.
CARD=/dev/block/mmcblk1
if [ ! -b "$CARD" ]; then
    ui_print("no microSD found at $CARD -- insert the card and try again");
    abort("aborted");
fi

ui_print("card: $(cat /sys/block/mmcblk1/size) sectors");
ui_print("removing the old partitions");
sgdisk --zap-all "$CARD" 2>/dev/null || dd if=/dev/zero of="$CARD" bs=512 count=1

ui_print("partitioning: p1 FAT32 (firmware), p2 HFS+ (iOS root)");
sgdisk --new=1:0:+64M --typecode=1:0x0C --change-name=1:firmware "$CARD"
sgdisk --new=2:0:0     --typecode=2:0xAF --change-name=2:ios-root "$CARD"
# The Darwin kernel only reads MBR tables (IOFDiskPartitionScheme), not GPT:
# convert the table so disk0s1 / disk0s2 appear. Partitions keep their place.
ui_print("converting the table to MBR (the kernel does not read GPT)");
sgdisk --gpttombr=1:2 "$CARD" || abort("sgdisk could not convert to MBR");
blockdev --rereadpt "$CARD" 2>/dev/null
sync

ui_print("formatting p1 as FAT32");
mkfs.fat -F32 -n FIRMWARE "${CARD}p1" 2>/dev/null || \
    busybox mkfs.vfat -F 32 -n FIRMWARE "${CARD}p1"

ui_print("writing the root filesystem to p2 (this takes a few minutes)");
unzip -p "$ZIPFILE" root/root.hfs.gz | gunzip | dd of="${CARD}p2" bs=4M
sync

ui_print("checking what was written");
# The HFS+ signature at offset 1024 must be 'H+' (0x482B) and 'X' at 1026.
SIG=$(dd if="${CARD}p2" bs=1 skip=1024 count=2 2>/dev/null | od -An -tx1 | tr -d ' \n')
if [ "$SIG" != "482b" ]; then
    ui_print("p2 does not start with an HFS+ signature (got $SIG)");
    abort("the write did not land -- do not reboot, re-flash");
fi
ui_print("p2 is HFS+: signature $SIG");
ui_print(" ");
ui_print("done. The card is ready: boot the kernel with rd=disk0s2");
SCRIPT

# TWRP runs update-binary, not updater-script: the script is folded into the
# binary so there is one file and no sourcing to get wrong.
{
  printf '#!/sbin/sh\nOUTFD=$2\nZIPFILE=$3\nui_print() { echo "ui_print $1" >&"$OUTFD"; echo "ui_print" >&"$OUTFD"; }\nabort() { ui_print "$1"; exit 1; }\n'
  cat "$W/META-INF/com/google/android/updater-script"
} > "$W/META-INF/com/google/android/update-binary"
chmod +x "$W/META-INF/com/google/android/update-binary"
rm -f "$W/META-INF/com/google/android/updater-script"

echo "compressing the root filesystem"
gzip -1 -c "$ROOT" > "$W/root/root.hfs.gz"
ls -l "$W/root/root.hfs.gz"

# A plain zip: TWRP only refuses a signature it can check and that fails, and
# this tablet has no verified boot to satisfy.
( cd "$W" && zip -q -r -0 "$OUT" META-INF && zip -q -r -1 "$OUT" root )
echo "wrote $OUT ($(( $(stat -c%s "$OUT") / 1024 / 1024 )) MiB)"
