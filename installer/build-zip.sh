#!/bin/sh
# Build goya-ios-installer.zip from installer/zip-src (+ files in ../build/p1 if present).
set -e
cd "$(dirname "$0")"
OUT=${1:-goya-ios-installer.zip}
rm -rf /tmp/zipbuild && cp -r zip-src /tmp/zipbuild
[ -d ../build/p1 ] && cp -r ../build/p1/. /tmp/zipbuild/p1/
( cd /tmp/zipbuild && zip -qr "$OLDPWD/$OUT" . -x '*.keep' )
echo "built $OUT"
