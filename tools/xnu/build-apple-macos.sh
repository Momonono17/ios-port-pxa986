#!/bin/bash
# Build XNU for the PXA988 on a macOS runner, from the Apple tree (Darwin 21).
#
# Why macOS: the Linux probe (tools/xnu/apple-armv7-probe.sh, run 47573626733)
# reached the host tools and stopped at
#
#   SETUP/kextsymboltool/kextsymboltool.c:23:10: fatal error: 'libc.h' file not found
#
# libc.h lives only in the macOS SDK, and so do the tools that emit a Mach-O
# (ld64, mig, cctools). Nothing armv7-specific had been compiled when it stopped.
# On a Mac those are simply there, so this script does not work around anything:
# it checks what the host has, then builds.
#
# What it does NOT yet have: a machine configuration for the PXA988. The Apple tree
# knows Apple's boards only, and a board is a set of files (board_config.h, a
# device tree, the platform expert glue), not a flag. This script reports that
# plainly instead of patching the tree into a shape nobody has reviewed.
#
# Usage: build-apple-macos.sh [tag]
#   TAG=xnu-8019.41.5 by default; any apple-oss-distributions/xnu tag works.
set -uo pipefail

TAG=${1:-${TAG:-xnu-8019.41.5}}
IOS=${IOS:-$HOME/ios-port}
SRC=$IOS/src/xnu-apple
LOG=$IOS/apple-macos-build.log
mkdir -p "$IOS/src" "$IOS/build"

say() { echo "=== $*" | tee -a "$LOG"; }

say "host: $(sw_vers -productVersion 2>/dev/null || echo 'not macOS') $(uname -m)"
say "target: $TAG"

# ---------------------------------------------------------------- host tools
# Named one by one so a missing one is the message, not a failure inside a
# Makefile five minutes later.
for t in xcrun ld64 clang mig bison flex m4 make; do
  if command -v "$t" >/dev/null 2>&1; then
    say "have: $t ($(command -v "$t"))"
  else
    say "missing: $t"
  fi
done
say "SDK: $(xcrun --show-sdk-path 2>/dev/null || echo none)"
say "clang: $(clang --version 2>/dev/null | head -1)"

# ---------------------------------------------------------------- source
if [ ! -d "$SRC/.git" ]; then
  git clone -q --filter=blob:none --no-checkout https://github.com/apple-oss-distributions/xnu.git "$SRC"
fi
git -C "$SRC" fetch -q --depth 1 origin "refs/tags/$TAG" || { say "cannot fetch $TAG"; exit 1; }
git -C "$SRC" checkout -q FETCH_HEAD
say "checked out $(git -C "$SRC" log --oneline -1)"
say "MasterVersion: $(head -1 "$SRC/config/MasterVersion")"

# ---------------------------------------------------------------- the board
# xnu/pxa988/apply-to-xnu-apple.sh puts the PXA988 into the tree: the machine
# configuration, the arch flags, board_config.h and the timebase selection in
# pe_identify_machine.c. It is run before the build and says what it wrote; if it
# fails the build still runs, on DEFAULT, so the log keeps its other use.
if [ -f "$(dirname "$0")/../../xnu/pxa988/apply-to-xnu-apple.sh" ]; then
  say "applying the PXA988 board"
  sh "$(dirname "$0")/../../xnu/pxa988/apply-to-xnu-apple.sh" "$SRC" 2>&1 | tee -a "$LOG" | tail -20
else
  say "xnu/pxa988/apply-to-xnu-apple.sh: not in the repository"
fi

# ---------------------------------------------------------------- machine config
# A build needs 'debug arm <machine>'. The Apple tree's machine configurations are
# Apple's own boards. Look for the one we want and say what is there if it is not.
MACH=PXA988
if grep -qi "^[[:space:]]*[a-z]*[[:space:]]*arm[[:space:]]*${MACH}\$" "$SRC/machine_configuration" 2>/dev/null; then
  say "machine configuration $MACH: present"
else
  say "machine configuration $MACH: ABSENT"
  say "the tree offers, for arm:"
  awk '$2 == "arm" {print "  " $0}' "$SRC/machine_configuration" 2>/dev/null | head -20
  say "a board is board_config.h + a device tree + platform expert glue, not a flag:"
  say "  xnu/osfmk/arm/board_config.h"
  say "  xnu/pexpert/arm/pe_identify_machine.c  (device_type -> timer, pic, uart)"
  say "  xnu/pexpert/arm/boot.h / a .dts compiled to a device tree"
  say "without them, 'debug arm PXA988' is a target that does not exist and make"
  say "will say so. Building DEFAULT instead proves the host can build ARM at all."
  MACH=DEFAULT
fi

# ---------------------------------------------------------------- build
# MEMORY_SIZE and the cpu counts come from sysctl here, so unlike the Linux probe
# nothing has to be supplied. -j is capped: an XNU build is memory hungry and a
# runner has 14 GB.
JOBS=${JOBS:-$(sysctl -n hw.ncpu 2>/dev/null || echo 4)}
[ "$JOBS" -gt 8 ] && JOBS=8
say "building debug arm $MACH with -j$JOBS"

cd "$SRC"
set +e
make TARGET_CONFIGS="debug arm $MACH" \
     SDKROOT="$(xcrun --show-sdk-path)" \
     OBJROOT="$IOS/build/obj" SYMROOT="$IOS/build/sym" DSTROOT="$IOS/build/dst" \
     MAKEJOBS="-j$JOBS" 2>&1 | tee -a "$LOG" | grep -vE '^make\[[0-9]+\]: (Leaving|Entering)' | tail -60
rc=${PIPESTATUS[0]}
set -e
say "make exited $rc"

# ---------------------------------------------------------------- what came out
find "$IOS/build/obj" -name 'mach_kernel' 2>/dev/null | while read -r k; do
  say "kernel: $k ($(stat -f %z "$k" 2>/dev/null || stat -c %s "$k") bytes)"
  file "$k" | tee -a "$LOG"
done
say "first real error, if any:"
grep -E 'error:|fatal error' "$LOG" 2>/dev/null | head -5

exit 0
