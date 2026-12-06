#!/bin/bash
# Build the first Darwin userland for this kernel: an HFS root volume with
# /sbin/launchd in it.
#
# The chain it plugs into is already in the tree:
#   gdboot --ramdisk test/root.hfs   ->  /chosen/memory-map/RAMDisk
#   IOKitBSDInit                     ->  mdevadd(), /dev/md0
#   boot arg rd=md0                  ->  IOFindBSDRoot() picks md0
#   hfs_mountroot()                  ->  the volume is the root
#   load_init_program()              ->  exec /sbin/launchd
#
# What was missing is this file: the kernel had HFS+ and the memory-disk
# driver compiled in (both are in the committed mach_kernel), but the volume
# with an init on it did not exist.
#
# Usage: tools/userland/mkrootfs.sh [output.hfs]
# Needs hfsutils (hformat, hmount, hmkdir, hcopy, hls, humount) on the host.
set -euo pipefail

HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../.." && pwd)
OUT=${1:-$ROOT/test/root.hfs}
INIT=$ROOT/userland/init/launchd
SIZE_MB=${ROOT_HFS_MB:-2}

for tool in hformat hmount hmkdir hcopy hls humount; do
    command -v "$tool" >/dev/null || {
        echo "error: $tool is missing (apt-get install -y hfsutils)" >&2
        exit 1
    }
done

mkdir -p "$(dirname "$INIT")"
python3 "$HERE/mkinit.py" --out "$INIT" --check

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

rm -f "$OUT"
dd if=/dev/zero of="$OUT" bs=1M count="$SIZE_MB" status=none

# HFS Standard, not HFS+: hformat is the tool that exists on Linux, and the
# kernel's hfs driver mounts both (it prints a deprecation line for this one).
HOME=$work hformat -l GOYA "$OUT" >/dev/null
HOME=$work hmount "$OUT" >/dev/null
trap 'HOME=$work humount >/dev/null 2>&1 || true; rm -rf "$work"' EXIT
HOME=$work hmkdir :sbin
HOME=$work hcopy "$INIT" :sbin:launchd
HOME=$work hls -l :sbin

sig=$(od -An -tx1 -j 1024 -N 2 "$OUT" | tr -d ' \n')
[ "$sig" = "4244" ] || { echo "error: no HFS signature at 1024 (got '$sig')" >&2; exit 1; }

# Read the file back out of the volume: proves the directory and the data fork.
HOME=$work hcopy :sbin:launchd "$work/launchd.out" >/dev/null
cmp -s "$work/launchd.out" "$INIT" || {
    echo "error: /sbin/launchd in the image differs from $INIT" >&2
    exit 1
}

HOME=$work humount >/dev/null
trap 'rm -rf "$work"' EXIT

echo "root.hfs: $OUT, $(stat -c%s "$OUT") bytes, HFS 'BD', /sbin/launchd $(stat -c%s "$INIT") bytes"
