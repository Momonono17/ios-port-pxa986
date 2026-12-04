#!/bin/bash
# Build ramdisk.dmg: the public darwin-on-arm debug ramdisk + tools/ramdisk/overlay.
# Runs on Linux (Codespace). Output: build/ramdisk/ramdisk.dmg
set -euo pipefail
HERE=$(cd "$(dirname "$0")/../.." && pwd); B=$HERE/build; mkdir -p "$B/ramdisk" "$B/tools"
sudo apt-get install -y -qq cmake build-essential libssl-dev zlib1g-dev git >/dev/null 2>&1 || true

if [ ! -x "$B/tools/hfsplus" ]; then
  rm -rf "$B/src-dmg"; git clone -q https://github.com/planetbeing/libdmg-hfsplus "$B/src-dmg"
  git -C "$B/src-dmg" apply "$HERE/patches/libdmg-hfsplus-openssl3.patch"
  cmake -S "$B/src-dmg" -B "$B/bld-dmg" -DCMAKE_BUILD_TYPE=Release -DCMAKE_POLICY_VERSION_MINIMUM=3.5 >/dev/null
  make -C "$B/bld-dmg" -j"$(nproc)" hfsplus dmg-bin 2>&1 | tail -2
  cp "$B/bld-dmg/hfs/hfsplus" "$B/bld-dmg/dmg/dmg" "$B/tools/"
fi
H=$B/tools/hfsplus

W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
git clone -q --depth 1 https://github.com/darwin-on-arm/ramdisk "$W/base"
cp "$W/base/ramdisk.dmg" "$W/rd.img"; cd "$W"
sed 's/\r$//' "$HERE/tools/ramdisk/overlay/etc/rc.goya" > rc.goya
"$H" rd.img extract /etc/rc.boot rc.boot
grep -q rc.goya rc.boot || sed -i 's|^exit 0$|[ -f /etc/rc.goya ] \&\& /bin/sh /etc/rc.goya\n\nexit 0|' rc.boot
grep -q rc.goya rc.boot || { echo "rc.boot has no final 'exit 0': cannot hook the report"; exit 1; }
"$H" rd.img rm /etc/rc.boot;  "$H" rd.img add rc.boot /etc/rc.boot;  "$H" rd.img chmod 755 /etc/rc.boot
"$H" rd.img rm /etc/rc.goya 2>/dev/null || true
"$H" rd.img add rc.goya /etc/rc.goya; "$H" rd.img chmod 755 /etc/rc.goya
"$H" rd.img cat /etc/rc.boot | tail -4
cp rd.img "$B/ramdisk/ramdisk.dmg"; ls -l "$B/ramdisk/ramdisk.dmg"
