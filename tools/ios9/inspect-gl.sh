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
EXT=/System/Library/Extensions/IMGSGX543GLDriver.bundle
say "-- listing $EXT"; $H $R ls "$EXT" 2>&1 | tee -a $OUT
$H $R extract "$EXT/IMGSGX543GLDriver" drv.bin 2>&1 | tail -1 | tee -a $OUT
$H $R cat "$EXT/Info.plist" 2>/dev/null | strings -a | head -40 | tee -a $OUT
if [ -s drv.bin ]; then
  ls -l drv.bin | tee -a $OUT
  say "-- symbol-like strings in the PowerVR driver"
  strings -a drv.bin | grep -E "^_?(gli|gld|GLI|GLD|IOAccel|IMG)[A-Za-z0-9_]+" | sort -u | head -120 | tee -a $OUT
  rm -f drv.bin
fi
say "== GLEngine.bundle (inside OpenGLES.framework) =="
GE=/System/Library/Frameworks/OpenGLES.framework/GLEngine.bundle
$H $R ls "$GE" 2>&1 | tee -a $OUT
$H $R extract "$GE/GLEngine" ge.bin 2>&1 | tail -1 | tee -a $OUT
if [ -s ge.bin ]; then
  ls -l ge.bin | tee -a $OUT
  strings -a ge.bin | grep -E "IOGLBundleName|GLDriver|IOAccelerator|GLD[A-Z]|gld[A-Z]|\.bundle|Software|AppleSoftware" | sort -u | head -80 | tee -a $OUT
  rm -f ge.bin
fi
say "== volume size check =="
ls -l $R | tee -a $OUT
say "== done: paste $D/$OUT (it is text, a few hundred lines at most) =="
