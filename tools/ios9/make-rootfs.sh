#!/bin/bash
# Build root.hfs.gz from Apple's own iPad2,1 IPSW, inside YOUR Codespace (nothing from Apple is
# stored in the repo). Usage:
#   tools/ios9/make-rootfs.sh            # iPad2,1, iOS 9.3.5 (13G36), public firmware key built in
#   ROOTFS_KEY=<hex> tools/ios9/make-rootfs.sh BUILD   # another build: give its root filesystem key
# Default key: root filesystem 058-49123-036.dmg of iPad2,1 13G36, from The Apple Wiki
# (Keys:Genoa 13G36 (iPad2,1)). Not yet checked against a real IPSW: the script stops if the
# decrypted image is not HFS+.
# Output: build/ios9/root.hfs.gz  (a 5 GiB HFS+ image, plain iOS root, NOT yet patched for boot)
set -euo pipefail
BUILD=${1:-13G36}
KEY=${ROOTFS_KEY:-f17d6a73913dfb7ca9df505d6b2a829e25797a89a9dba446d5cfef671c0b500fb201958b}
[[ $KEY =~ ^([0-9a-fA-F]{64}|[0-9a-fA-F]{72})$ ]] || { echo "ROOTFS_KEY must be 64 or 72 hex digits"; exit 1; }
HERE=$(cd "$(dirname "$0")/../.." && pwd); OUT=$HERE/build/ios9; mkdir -p "$OUT" && cd "$OUT"

sudo apt-get install -y -qq cmake build-essential libssl-dev zlib1g-dev bzip2 jq unzip curl git >/dev/null

if [ ! -x tools/dmg ]; then
  git clone -q https://github.com/planetbeing/libdmg-hfsplus src
  git -C src apply "$HERE/patches/libdmg-hfsplus-openssl3.patch"
  cmake -S src -B bld -DCMAKE_BUILD_TYPE=Release -DCMAKE_POLICY_VERSION_MINIMUM=3.5 >/dev/null
  make -C bld hfsplus dmg-bin >bld.log 2>&1 || { grep -n "rror" bld.log | head -20; tail -30 bld.log; exit 1; }
  mkdir -p tools && cp bld/hfs/hfsplus bld/dmg/dmg tools/
fi

# Use an IPSW you already have (an .ipsw is a zip): IPSW=/path/file, or build/ios9/ipsw.zip, or any
# *iPad2,1*9.3.5*.ipsw/.zip in build/ or build/ios9/. Otherwise download it from Apple (ipsw.me API).
if [ ! -f ipsw.zip ]; then
  SRC=${IPSW:-$(ls -1 "$HERE"/build/*iPad2,1*9.3.5*.ipsw "$HERE"/build/*iPad2,1*9.3.5*.zip "$OUT"/*iPad2,1*9.3.5*.ipsw "$OUT"/*iPad2,1*9.3.5*.zip 2>/dev/null | head -1 || true)}
  if [ -n "$SRC" ] && [ -f "$SRC" ]; then
    echo "using local IPSW: $SRC"; ln -sf "$(readlink -f "$SRC")" ipsw.zip
  else
    URL=$(curl -fsSL "https://api.ipsw.me/v4/device/iPad2,1?type=ipsw" | jq -r --arg b "$BUILD" '.firmwares[]|select(.buildid==$b)|.url')
    [ -n "$URL" ] || { echo "no IPSW for iPad2,1 build $BUILD"; exit 1; }
    echo "downloading $URL"; curl -fL --retry 3 -o ipsw.zip "$URL"
  fi
fi
unzip -l ipsw.zip >/dev/null 2>&1 || { echo "ipsw.zip is not a valid zip"; exit 1; }
unzip -l ipsw.zip | grep -q "058-49123-036.dmg\|\.dmg" || { echo "no .dmg in this IPSW"; exit 1; }

# the root filesystem (named for 13G36, otherwise the biggest .dmg in the IPSW)
if [ "$BUILD" = 13G36 ]; then DMG=058-49123-036.dmg   # iPad2,1 root filesystem
else DMG=$(unzip -l ipsw.zip | awk '/\.dmg$/{print $1, $4}' | sort -rn | head -1 | cut -d' ' -f2); fi
echo "root dmg: $DMG"
unzip -o -q ipsw.zip "$DMG" -d .
./tools/dmg extract "$DMG" rootfs.hfs -k "$KEY"
file rootfs.hfs | grep -qi "hfs" || { echo "decrypt failed: wrong key or build"; exit 1; }

# grow to ROOT_GIB GiB (default 5, 5 is the least the installer takes; p2 takes the rest of the card up to 32 GiB). The installer's partition 2 expects (volume size must equal partition size)
./tools/hfsplus rootfs.hfs grow $((${ROOT_GIB:-5}*1024*1024*1024))
gzip -9 -c rootfs.hfs > root.hfs.gz
ls -l root.hfs.gz
echo "next: copy root.hfs.gz to \\goya\\ on the SD card (p1), then flash the installer zip"
