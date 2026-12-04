#!/bin/sh
# Build goya-ios-installer.zip from installer/zip-src (+ files in ../build/p1 if present).
set -e
cd "$(dirname "$0")"
OUT=${1:-goya-ios-installer.zip}
rm -rf /tmp/zipbuild && cp -r zip-src /tmp/zipbuild
[ -d ../build/p1 ] && cp -r ../build/p1/. /tmp/zipbuild/p1/
# Empty FAT32 for p1 (exactly 2 GiB, compresses to a few KB): the recovery needs no mkfs.
if command -v mkfs.fat >/dev/null; then
  truncate -s 2G /tmp/p1.img && mkfs.fat -F 32 -n DARWIN /tmp/p1.img >/dev/null
  gzip -9 -c /tmp/p1.img > /tmp/zipbuild/p1-empty.img.gz && rm /tmp/p1.img
else
  echo "warning: no mkfs.fat here, zip will rely on the recovery's" >&2
fi
( cd /tmp/zipbuild && zip -qr "$OLDPWD/$OUT" . -x '*.keep' )
echo "built $OUT"
