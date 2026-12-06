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
KCFG_UC=$(printf '%s' "$KCFG" | tr 'a-z' 'A-Z')
MCFG_UC=$(printf '%s' "$MCFG" | tr 'a-z' 'A-Z')
OBJ=$OUT/obj/${KCFG_UC}_ARM_${MCFG_UC}

run_make() {
  make TARGET_CONFIGS="$KCFG arm $MCFG" \
    XCRUN=$T/bin/xcrun SDKROOT=/ HOST_SDKROOT=/ HOST_CC="$T/bin/host-clang" \
    OBJROOT=$OUT/obj SYMROOT=$OUT/sym DSTROOT=$OUT/dst \
    MAKEJOBS=-j16 "${EXTRA[@]}"
}

# A release build compiles every bsd object and then stops the link with
# "No rule to make target '.../bsd/RELEASE/bsd.filelist'": the rule that writes
# that list lives in bsd/RELEASE/Makefile, which doconf generates during the
# same make run, and the top-level graph never asks for the list by name. Ask
# for it directly -- the objects are already built -- then let make finish.
# Kept in one place so a real compile error still ends the script with make's
# own message.
if ! run_make; then
  echo "=== make stopped; asking for bsd.filelist and running it again" >&2
  if [ -d "$OBJ/bsd/RELEASE" ]; then
    make -C "$OBJ/bsd/RELEASE" \
      SRCROOT=$PWD OBJROOT=$OUT/obj TARGET="$OBJ/bsd/RELEASE" \
      RELATIVE_SOURCE_PATH=bsd \
      KERNEL_CONFIG=$KCFG_UC ARCH_CONFIG=ARM MACHINE_CONFIG=$MCFG_UC \
      XCRUN=$T/bin/xcrun SDKROOT=/ HOST_SDKROOT=/ HOST_CC="$T/bin/host-clang" \
      bsd.filelist || true
  fi
  run_make
fi
