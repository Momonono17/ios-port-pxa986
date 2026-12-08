#!/bin/bash
# Round 2: how does iOS 9 build the GL driver bundle name? Reads the dyld cache of YOUR rootfs.
# Output: build/ios9/gl-report2.txt (text). Needs build/ios9/rootfs.hfs.
set -uo pipefail
HERE=$(cd "$(dirname "$0")/../.." && pwd); D=$HERE/build/ios9; cd "$D" || exit 1
H=./tools/hfsplus; R=rootfs.hfs; OUT=gl-report2.txt; : > $OUT
C=/System/Library/Caches/com.apple.dyld/dyld_shared_cache_armv7
[ -f cache.bin ] || $H $R extract $C cache.bin >/dev/null 2>&1
strings -a cache.bin > cache.str
say(){ echo "$*" | tee -a $OUT; }
say "== strings around IMGSGX543-124.1 (-6/+6 lines) =="
grep -n -B6 -A6 -F "IMGSGX543-124.1" cache.str | cut -c1-200 | head -60 | tee -a $OUT
say "== bundle-name / GL driver related keys =="
grep -a -i -E "BundleName|GLBundle|IOGL[A-Za-z]*|GLDriver|DriverBundle|IOAcceleratorES|accelerator-name|IOClass.*GL" cache.str | sort -u | cut -c1-160 | head -60 | tee -a $OUT
say "== dlopen/bundle path format strings with GLDriver =="
grep -a -E "%s.*GLDriver|GLDriver.*%s|Extensions/%s|\.bundle/%s" cache.str | sort -u | cut -c1-200 | head -20 | tee -a $OUT
say "== software renderer hints =="
grep -a -i -E "AppleSoftwareRenderer|SoftwareRenderer|software renderer|kEAGLRenderingAPI|EAGL_DRIVER|OPENGLES_" cache.str | sort -u | cut -c1-160 | head -30 | tee -a $OUT
rm -f cache.str cache.bin
say "== done: paste $D/$OUT =="
