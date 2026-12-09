#!/bin/sh
# Build the TWRP zip. Optional inputs are picked up from ../build when present:
#   build/boot/boot.img            only with WITH_BOOT=1 (S-Boot): flashed to the KERNEL partition. Default: not in the zip
#   build/ramdisk/ramdisk.dmg      -> p1/darwin/ramdisk.dmg   (tools/ramdisk/build-ramdisk.sh)
#   build/ios9/root.hfs.gz         -> rootfs/root.hfs.gz, streamed to p2 (tools/ios9/make-rootfs.sh)
#   build/p1/...                   copied into p1 (EFI loader, kernel, device tree)
#   NO_ROOTFS=1 installer/build-zip.sh small.zip   -> light zip (a few MB): copy root.hfs.gz to \goya\ on the card instead
# A zip with root.hfs.gz holds Apple's code: for your own use, never publish it.
set -e
cd "$(dirname "$0")"
OUT=${1:-goya-ios-installer.zip}; case "$OUT" in /*) ;; *) OUT=$(pwd)/$OUT;; esac
B=../build
rm -rf /tmp/zipbuild && cp -r zip-src /tmp/zipbuild
# default: a card that is not ours is erased with no marker file and no typing (NO_FORCE_ERASE=1 to require GOYA_ERASE_ME)
[ -z "$NO_FORCE_ERASE" ] && : > /tmp/zipbuild/force-erase
[ -d $B/p1 ] && cp -r $B/p1/. /tmp/zipbuild/p1/
# boot.img is only for S-Boot (flashed to KERNEL). With U-Boot, `fastboot boot` is used: nothing is flashed.
[ -n "$WITH_BOOT" ] && [ -f $B/boot/boot.img ] && mkdir -p /tmp/zipbuild/boot && cp $B/boot/boot.img /tmp/zipbuild/boot/
[ -f $B/ramdisk/ramdisk.dmg ] && cp $B/ramdisk/ramdisk.dmg /tmp/zipbuild/p1/darwin/
if [ -z "$NO_ROOTFS" ] && [ -f $B/ios9/root.hfs.gz ]; then mkdir -p /tmp/zipbuild/rootfs && cp $B/ios9/root.hfs.gz /tmp/zipbuild/rootfs/; fi
# Empty FAT32 for p1 (exactly 2 GiB, compresses to a few KB): the recovery needs no mkfs.
if command -v mkfs.fat >/dev/null; then
  truncate -s 2G /tmp/p1.img && mkfs.fat -F 32 -n DARWIN /tmp/p1.img >/dev/null
  gzip -9 -c /tmp/p1.img > /tmp/zipbuild/p1-empty.img.gz && rm /tmp/p1.img
else
  echo "warning: no mkfs.fat here, zip will rely on the recovery's" >&2
fi
rm -f "$OUT"
( cd /tmp/zipbuild && zip -qr9 "$OUT" . -x 'rootfs/*' -x '*.keep' )
[ -d /tmp/zipbuild/rootfs ] && ( cd /tmp/zipbuild && zip -q0 "$OUT" rootfs/root.hfs.gz )   # already gzip: store
echo "built $OUT"; unzip -l "$OUT" | tail -n +4 | awk '{print $1, $4}' | head -20
