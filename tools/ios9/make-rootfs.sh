#!/bin/bash
# Build root.hfs.gz from Apple's own iPad2,1 IPSW, inside YOUR Codespace (nothing from Apple is
# stored in the repo). Usage:
#   ROOTFS_KEY=<64 hex chars> tools/ios9/make-rootfs.sh [BUILD]      # BUILD default 13G36 (iOS 9.3.5)
# The key is the "RootFS" key for iPad2,1 and that build on the iPhone Wiki firmware-keys page.
# Output: build/ios9/root.hfs.gz  (a 2 GiB HFS+ image, plain iOS root, NOT yet patched for boot)
set -euo pipefail
BUILD=${1:-13G36}
KEY=${ROOTFS_KEY:?set ROOTFS_KEY to the 64-hex-digit root filesystem key}
[[ $KEY =~ ^[0-9a-fA-F]{64}$ ]] || { echo "ROOTFS_KEY must be 64 hex digits"; exit 1; }
HERE=$(cd "$(dirname "$0")/../.." && pwd); OUT=$HERE/build/ios9; mkdir -p "$OUT" && cd "$OUT"

sudo apt-get install -y -qq cmake build-essential libssl-dev zlib1g-dev bzip2 jq unzip curl git >/dev/null

if [ ! -x tools/dmg ]; then
  git clone -q https://github.com/planetbeing/libdmg-hfsplus src
  git -C src apply "$HERE/patches/libdmg-hfsplus-openssl3.patch"
  cmake -S src -B bld -DCMAKE_BUILD_TYPE=Release -DCMAKE_POLICY_VERSION_MINIMUM=3.5 >/dev/null
  make -C bld -j"$(nproc)" hfsplus dmg-bin 2>&1 | tail -2
  mkdir -p tools && cp bld/hfs/hfsplus bld/dmg/dmg tools/
fi

# Apple's download URL for this exact build, from the public ipsw.me API
URL=$(curl -fsSL "https://api.ipsw.me/v4/device/iPad2,1?type=ipsw" | jq -r --arg b "$BUILD" '.firmwares[]|select(.buildid==$b)|.url')
[ -n "$URL" ] || { echo "no IPSW for iPad2,1 build $BUILD"; exit 1; }
echo "downloading $URL"
[ -f ipsw.zip ] || curl -fL --retry 3 -o ipsw.zip "$URL"

# the root filesystem is the biggest .dmg in the IPSW
DMG=$(unzip -l ipsw.zip | awk '/\.dmg$/{print $1, $4}' | sort -rn | head -1 | cut -d' ' -f2)
echo "root dmg: $DMG"
unzip -o -q ipsw.zip "$DMG" -d .
./tools/dmg extract "$DMG" rootfs.hfs -k "$KEY"
file rootfs.hfs | grep -qi "hfs" || { echo "decrypt failed: wrong key or build"; exit 1; }

# grow to the 2 GiB the installer's partition 2 expects (volume size must equal partition size)
./tools/hfsplus rootfs.hfs grow $((2048*1024*1024))
gzip -9 -c rootfs.hfs > root.hfs.gz
ls -l root.hfs.gz
echo "next: copy root.hfs.gz to \\goya\\ on the SD card (p1), then flash the installer zip"
