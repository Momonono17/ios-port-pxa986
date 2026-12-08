#!/bin/bash
# Report which GL driver iOS 9 really loads and how it is named, from YOUR rootfs
# (build/ios9/rootfs.hfs, made by make-rootfs.sh). Writes build/ios9/gl-report.txt (small, text only).
set -uo pipefail
HERE=$(cd "$(dirname "$0")/../.." && pwd); D=$HERE/build/ios9; cd "$D" || exit 1
H=./tools/hfsplus; R=rootfs.hfs; OUT=gl-report.txt; : > $OUT
say(){ echo "$*" | tee -a $OUT; }
[ -f $R ] || { echo "run tools/ios9/make-rootfs.sh first (needs $D/$R)"; exit 1; }

say "== Extensions mentioning GL/GPU =="
$H $R ls /System/Library/Extensions 2>&1 | grep -i -E "GL|SGX|IMG|AGX|Accel|Graphics" | tee -a $OUT
say "== OpenGLES / GLEngine / QuartzCore files outside the cache =="
for p in /System/Library/Frameworks/OpenGLES.framework /System/Library/PrivateFrameworks/GLEngine.framework; do
  say "-- $p"; $H $R ls $p 2>&1 | head -20 | tee -a $OUT; done

say "== dyld shared cache (iOS 9 frameworks live in it) =="
C=/System/Library/Caches/com.apple.dyld/dyld_shared_cache_armv7
$H $R extract $C cache.bin 2>&1 | tail -1 | tee -a $OUT
if [ -f cache.bin ]; then
  ls -l cache.bin | tee -a $OUT
  strings -a cache.bin | grep -E "IOGLBundleName|GLDriver|IMGSGX|gliCreateContext|gliAttachDrawable|gliSwapBuffers|GLIFunctionDispatch|IOAccelerator" | sort -u | head -80 | tee -a $OUT
  rm -f cache.bin
fi

say "== the PowerVR driver bundle itself =="
B=$($H $R ls /System/Library/Extensions 2>/dev/null | grep -i "SGX.*GLDriver" | head -1)
say "bundle: ${B:-not found}"
if [ -n "$B" ]; then
  $H $R ls "/System/Library/Extensions/$B" | tee -a $OUT
  N=${B%.bundle}; $H $R extract "/System/Library/Extensions/$B/$N" drv.bin 2>&1 | tail -1
  [ -f drv.bin ] && { ls -l drv.bin | tee -a $OUT; strings -a drv.bin | grep -E "^_?(gli|gld|GLI|GLD)[A-Za-z]+" | sort -u | head -80 | tee -a $OUT; rm -f drv.bin; }
fi
say "== done: paste the first ~80 lines of $D/$OUT =="
