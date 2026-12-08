#!/bin/bash
# Round 4: full list of gld* entry points GLEngine expects from a driver. Output: build/ios9/gl-report4.txt
set -uo pipefail
HERE=$(cd "$(dirname "$0")/../.." && pwd); D=$HERE/build/ios9; cd "$D" || exit 1
H=./tools/hfsplus; R=rootfs.hfs; OUT=gl-report4.txt; : > $OUT
C=/System/Library/Caches/com.apple.dyld/dyld_shared_cache_armv7
[ -f cache.bin ] || $H $R extract $C cache.bin >/dev/null 2>&1
strings -a cache.bin > cache.str
say(){ echo "$*" | tee -a $OUT; }
say "== block after the loader string (+90 lines) =="
grep -n -A90 -F "/System/Library/Extensions/%s.bundle/%s" cache.str | sed -n '1,95p' | cut -c1-120 | tee -a $OUT
say "== all gld[A-Z]* names (unique) =="
grep -a -E "^gld[A-Z][A-Za-z0-9]+$" cache.str | sort -u | tee -a $OUT
say "== IOGLESBundleName context (-4/+2) =="
grep -n -B4 -A2 -F "IOGLESBundleName" cache.str | cut -c1-120 | tee -a $OUT
rm -f cache.str cache.bin
say "== done: paste $D/$OUT =="
