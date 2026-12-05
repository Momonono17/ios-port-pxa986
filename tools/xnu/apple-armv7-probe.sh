#!/bin/bash
# Does xnu-8019.41.5 (Darwin 21, iOS 15) still build for armv7 on a Linux runner?
#
# The answer decides the whole kernel direction. Everything in the repository is
# built on xnu-hd2, whose config/MasterVersion says 13.0.0 -- Darwin 13, the iOS 6/7
# kernel. The ask is Darwin 15+, and the Apple sources do carry osfmk/arm and
# pexpert/arm for armv7 in the 8019 tag (cpuid.h knows the Cortex-A9), so the
# question is not the code: it is the build.
#
# This script does not try to produce a bootable kernel. It tries to get as far as
# possible and records exactly where it stops, because that boundary is what the
# next decision depends on:
#
#   * if the build runs far enough to compile osfmk/arm, the Linux runner is enough
#     and the work is a board class + a device tree;
#   * if it stops at configuration or at the toolchain, the answer is the build
#     system (bsdmake, xcrun, mig) and that is a different, larger job.
#
# Nothing here is assumed: every step prints what it found, and the run keeps its
# log as an artifact so a failure is readable after the runner is gone.
set -uo pipefail

TAG=${TAG:-xnu-8019.41.5}
IOS=${IOS:-$HOME/ios-port}
SRC=$IOS/src/xnu-apple
LOG=$IOS/apple-build.log
mkdir -p "$IOS/src" "$IOS/build"

say() { echo "=== $*" | tee -a "$LOG"; }

say "target $TAG, in $SRC"

# ---------------------------------------------------------------- source
if [ ! -d "$SRC/.git" ]; then
  # Blobless and shallow: the tree is large and only the ARM half is interesting.
  git clone -q --filter=blob:none --no-checkout https://github.com/apple-oss-distributions/xnu.git "$SRC"
fi
git -C "$SRC" fetch -q --depth 1 origin "refs/tags/$TAG" || {
  say "cannot fetch $TAG"; exit 1; }
git -C "$SRC" checkout -q FETCH_HEAD

say "checked out $(git -C "$SRC" log --oneline -1)"
say "MasterVersion: $(head -1 "$SRC/config/MasterVersion")"

# ------------------------------------------------- what the tree says it needs
# Read rather than assumed: these are the facts the decision rests on.
say "osfmk/arm: $(ls "$SRC/osfmk/arm" 2>/dev/null | wc -l) files"
say "pexpert/arm: $(ls "$SRC/pexpert/arm" 2>/dev/null | wc -l) files"
say "Cortex-A9 in cpuid.h: $(grep -c CPU_PART_CORTEXA9 "$SRC/osfmk/arm/cpuid.h" 2>/dev/null)"
say "armv7 in MakeInc.top: $(grep -c 'armv7' "$SRC/makedefs/MakeInc.top" 2>/dev/null)"
say "image_base for armv7: $(grep -o 'image_base,0x[0-9a-f]*' "$SRC/makedefs/MakeInc.def" | head -1)"

# The build system wants a macOS host: bsdmake, xcrun, mig, and a Mach-O toolchain.
# Say which of them exist here, so the log names the missing piece instead of
# failing inside a Makefile five minutes later.
for t in make bsdmake xcrun mig clang ld64 bison flex; do
  if command -v "$t" >/dev/null 2>&1; then
    say "have: $t ($(command -v "$t"))"
  else
    say "missing: $t"
  fi
done

# ---------------------------------------------------------------- the attempt
# One target, one machine: debug, arm, and the closest machine configuration the
# Apple tree offers for a non-Apple SoC. The run is expected to stop; the point is
# where.
say "starting the build"
cd "$SRC"
set +e
make TARGET_CONFIGS="debug arm DEFAULT" \
     SDKROOT=/ \
     OBJROOT="$IOS/build/obj" SYMROOT="$IOS/build/sym" DSTROOT="$IOS/build/dst" \
     MAKEJOBS=-j4 2>&1 | tee -a "$LOG" | tail -40
rc=${PIPESTATUS[0]}
set -e

say "make exited $rc"

# What the attempt produced, whether it failed or not.
find "$IOS/build/obj" -name 'mach_kernel' 2>/dev/null | while read -r k; do
  say "kernel: $k ($(stat -c %s "$k") bytes)"
  head -c 4 "$k" | od -An -tx1 | tee -a "$LOG"
done
if [ ! -d "$IOS/build/obj" ] || [ -z "$(ls -A "$IOS/build/obj" 2>/dev/null)" ]; then
  say "nothing was written to the object directory"
fi

say "last lines of the log:"
tail -25 "$LOG"
exit 0
