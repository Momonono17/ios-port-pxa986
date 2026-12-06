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
K=$OBJ/mach_kernel

run_make() {
  make TARGET_CONFIGS="$KCFG arm $MCFG" \
    XCRUN=$T/bin/xcrun SDKROOT=/ HOST_SDKROOT=/ HOST_CC="$T/bin/host-clang" \
    OBJROOT=$OUT/obj SYMROOT=$OUT/sym DSTROOT=$OUT/dst \
    MAKEJOBS=-j16 "${EXTRA[@]}"
}

# The bsd filelist is written by a rule that only exists in the Makefile doconf
# generates during the run, and the top-level graph never asks for that file by
# name: the release link stops with "No rule to make target '.../bsd.filelist'".
# The objects are built by then, so ask for the list directly.
make_bsd_filelist() {
  [ -d "$OBJ/bsd/RELEASE" ] || return 0
  make -C "$OBJ/bsd/RELEASE" \
    SRCROOT=$PWD OBJROOT=$OUT/obj TARGET="$OBJ/bsd/RELEASE" \
    RELATIVE_SOURCE_PATH=bsd \
    KERNEL_CONFIG=$KCFG_UC ARCH_CONFIG=ARM MACHINE_CONFIG=$MCFG_UC \
    XCRUN=$T/bin/xcrun SDKROOT=/ HOST_SDKROOT=/ HOST_CC="$T/bin/host-clang" \
    bsd.filelist || true
}

# The top-level make can return 0 with the link failed (its recipe runs the
# real build in a subshell), so the kernel itself is the success test. One
# retry: the first pass generates the per-component makefiles, the second can
# use them.
if ! run_make || [ ! -f "$K" ]; then
  echo "=== no mach_kernel after make; asking for bsd.filelist, second pass" >&2
  make_bsd_filelist
  run_make
fi
[ -f "$K" ] || { echo "error: no kernel at $K after two make passes" >&2; exit 1; }
