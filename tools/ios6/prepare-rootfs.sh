#!/bin/bash
# Prepare an iPad 2 iOS 6.1.3 root filesystem for this tablet, on the user's
# own machine, from their own IPSW.
#
# Apple's files are never redistributed: this script ships no content, it only
# rearranges a copy the user already has. Download the IPSW yourself, decrypt it
# with your own key, and point this at the result.
#
#   prepare-rootfs.sh <ipsw> <rootfs.dmg> <vfdecrypt-key> [size_mb]
#
# Example (iOS 6.1.3, iPad2,1, build 10B329):
#   prepare-rootfs.sh ~/iPad2,1_6.1.3_10B329_Restore.ipsw 048-2634-005.dmg <key> 2048
#
# The key is published per device and build on theiphonewiki.com and
# api.ipsw.me -- it is not a secret, but it is not ours to ship either.
#
# What it produces: build/root.hfs, a 2 GiB HFS+ volume that becomes the card's
# partition 2 and is mounted as / by the kernel (rd=disk0s2).
#
# Requires: dmg and hfsplus (build them with tools/ios6/build-hfs-tools.sh),
# unzip. Everything runs on Linux or in WSL; nothing here needs macOS.
set -euo pipefail

HERE=$(cd "$(dirname "$0")" && pwd)
IOS=${IOS:-$HERE/../../build}
IPSW=${1:?usage: prepare-rootfs.sh <ipsw> <rootfs.dmg> <key> [size_mb]}
DMG=${2:?missing the root filesystem dmg name inside the ipsw}
KEY=${3:?missing the vfdecrypt key}
MB=${4:-2048}

DMGTOOL=${DMGTOOL:-dmg}
HFSPLUS=${HFSPLUS:-hfsplus}

for t in "$DMGTOOL" "$HFSPLUS" unzip; do
    command -v "$t" >/dev/null || { echo "missing tool: $t (see build-hfs-tools.sh)" >&2; exit 1; }
done

BUILD=$(basename "$IPSW" | sed -E 's/.*_([0-9A-Za-z]+)_Restore\.ipsw/\1/')
[ -n "$BUILD" ] || BUILD=unknown
O=$IOS/ios/$BUILD
mkdir -p "$O" "$IOS/rootfs"
cd "$O"

if [ ! -f "$DMG" ]; then
    echo "extracting $DMG from $IPSW"
    unzip -o -q "$IPSW" "$DMG"
fi
ls -l "$DMG"

# A FileVault (encrcdsa) image needs the key; a plain one does not, and saying
# so is better than failing with a cryptic error later.
if head -c 8 "$DMG" | grep -q encrcdsa; then
    echo "decrypting $DMG"
    "$DMGTOOL" extract "$DMG" "$O/rootfs.hfs" -k "$KEY" | tail -3
else
    echo "$DMG is not encrypted: copying it as is"
    cp "$DMG" "$O/rootfs.hfs"
fi

OUT=$IOS/rootfs/root.hfs
echo "growing to ${MB} MiB -> $OUT"
cp "$O/rootfs.hfs" "$OUT"
"$HFSPLUS" "$OUT" grow $((MB * 1024 * 1024)) >/dev/null

# Root mounted from the card's second partition, read-write, and nothing else:
# the tablet has no separate /private/var, and an fstab that expects one makes
# launchd fail early with no message.
"$HFSPLUS" "$OUT" rm /etc/fstab >/dev/null 2>&1 || true
printf '/dev/disk0s2 / hfs rw 0 1\n' > "$O/fstab"
"$HFSPLUS" "$OUT" add "$O/fstab" /etc/fstab >/dev/null

# Prove it opens, rather than discovering it on the tablet.
"$HFSPLUS" "$OUT" ls / | head -20
ls -l "$OUT"
echo
echo "next: tools/ios6/write-card.sh /dev/sdX $OUT   (or push-root.sh over adb in TWRP)"
