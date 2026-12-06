#!/bin/bash
# Build winocm/xnu-hd2 XNU on Linux with the ios-port toolchain.
# Usage: build-xnu.sh [kernel-config] [machine-config] [extra make args...]
set -uo pipefail
IOS=${IOS:-$HOME/ios-port}
T=$IOS/toolchain
KCFG=${1:-debug}; MCFG=${2:-armpba8}; shift 2 2>/dev/null || true
OUT=$IOS/build/xnu
mkdir -p $OUT/obj $OUT/sym $OUT/dst
export PATH=$T/bin:$T/xbin:$PATH
cd $IOS/src/xnu-hd2/xnu
EXTRA=("$@")

run_make() {
  make TARGET_CONFIGS="$KCFG arm $MCFG" \
    XCRUN=$T/bin/xcrun SDKROOT=/ HOST_SDKROOT=/ HOST_CC="$T/bin/host-clang" \
    OBJROOT=$OUT/obj SYMROOT=$OUT/sym DSTROOT=$OUT/dst \
    MAKEJOBS=-j16 "${EXTRA[@]}"
}

# One pass is not enough: the bsd component's Makefile (bsd/RELEASE/Makefile,
# the one that knows how to write bsd.filelist) is generated while the top-level
# make is already running, so the link in that same pass can stop with
# "No rule to make target '.../bsd/RELEASE/bsd.filelist'".  A second make finds
# the file, the rule and the objects already built, and only finishes the link.
# Nothing is deleted between the two, so objects are not rebuilt.
if ! run_make; then
  echo "=== make stopped; running it once more without cleaning (generated" >&2
  echo "    bsd makefile only exists after the first pass)" >&2
  run_make
fi
