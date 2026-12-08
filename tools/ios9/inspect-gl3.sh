#!/bin/bash
# Round 3: where does the "%s.bundle/%s" GL loader get its names? Output: build/ios9/gl-report3.txt
set -uo pipefail
HERE=$(cd "$(dirname "$0")/../.." && pwd); D=$HERE/build/ios9; cd "$D" || exit 1
H=./tools/hfsplus; R=rootfs.hfs; OUT=gl-report3.txt; : > $OUT
C=/System/Library/Caches/com.apple.dyld/dyld_shared_cache_armv7
[ -f cache.bin ] || $H $R extract $C cache.bin >/dev/null 2>&1
strings -a cache.bin > cache.str
say(){ echo "$*" | tee -a $OUT; }
say "== around /System/Library/Extensions/%s.bundle/%s (-12/+12) =="
grep -n -B12 -A12 -F "/System/Library/Extensions/%s.bundle/%s" cache.str | cut -c1-160 | tee -a $OUT
say "== IOGL* / IOAccel* / GLES keys =="
grep -a -E "^IOGL|^IOAccel|IOGLES|GLESBundle|IOGLBundle|^IOGLESDriver|GLDriverName|IOAcceleratorES" cache.str | sort -u | cut -c1-120 | head -50 | tee -a $OUT
say "== around IMGSGX543GLDriver other hits =="
grep -n -F "GLDriver" cache.str | cut -c1-140 | head -30 | tee -a $OUT
say "== around GLEngine =="
grep -n -E "GLEngine|AppleGLEngine" cache.str | cut -c1-140 | head -20 | tee -a $OUT
rm -f cache.str cache.bin
say "== done: paste $D/$OUT =="
