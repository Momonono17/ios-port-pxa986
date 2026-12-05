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

# ------------------------------------------------------- macOS-only assumptions
# The first attempt died in the makefiles, before compiling anything:
#
#   make: /usr/bin/xcrun: No such file or directory
#   make: sw_vers: No such file or directory
#   sysctl: cannot stat /proc/sys/hw/memsize
#   arithmetic expression: expecting primary: " * 4294967296"
#   MakeInc.cmd:479: *** invalid second argument to 'wordlist' function: empty value
#
# The last one is the real stop: MakeInc.top sets
# MEMORY_SIZE := $(shell /usr/sbin/sysctl -n hw.memsize), and on Linux that is
# empty, so the parallel-build count is empty and `wordlist` fails. Everything
# else on that list is noise from the same assumption -- a macOS host.
#
# MEMORY_SIZE is a plain make variable, so it can be given on the command line.
# That is not a hack around the build: it is the value the host was supposed to
# supply, and the machine running this knows it.
#
# The second attempt showed the same for SYSCTL_HW_PHYSICALCPU, which the Makefile
# also reads with sysctl and which feeds the same expression -- so the cpu counts
# go on the command line too. A variable given on the make line overrides the
# export in the Makefile, which is why this works without editing the tree.
MEM_MB=$(awk '/MemTotal/ {print int($2/1024)}' /proc/meminfo 2>/dev/null || echo 0)
[ "$MEM_MB" -gt 0 ] 2>/dev/null || MEM_MB=4096
MEM_BYTES=$((MEM_MB * 1024 * 1024))
CPUS=$(nproc 2>/dev/null || echo 4)
say "host: ${MEM_MB} MiB, ${CPUS} cpus (given to the build as MEMORY_SIZE and the cpu counts)"

# ------------------------------------------------------- the host tools
# Third attempt got much further: the makefiles ran, SETUP/config was built, and it
# stopped on the first macOS tool they expect:
#
#   FLEX lexer.yy.c
#   env: '-o': No such file or directory
#   make[5]: *** [SETUP/config/Makefile:35: lexer.yy.c] Error 127
#
# HOST_FLEX is `$(XCRUN) -sdk $(HOST_SDKROOT) -find flex`. XCRUN is a stub here, so
# the value is empty and the recipe runs `env M4= flex -o ...` with no program --
# hence "'-o': No such file or directory". Every host tool comes from the same
# lookup, so each one is passed on the make line. The tree is untouched: these are
# variables MakeInc.cmd only fills in when they are undefined, and a command-line
# value is defined.
#
# gm4 is a name macOS gives GNU m4; on Linux it is plain m4, so it is looked up
# under both names and the build is told the one that exists.
find_tool() { command -v "$1" 2>/dev/null || command -v "$2" 2>/dev/null; }
HOST_FLEX=$(find_tool flex lex) || HOST_FLEX=
HOST_BISON=$(find_tool bison yacc) || HOST_BISON=
HOST_GM4=$(find_tool gm4 m4) || HOST_GM4=
say "host tools: FLEX=${HOST_FLEX:-none} BISON=${HOST_BISON:-none} GM4=${HOST_GM4:-none}"
for v in HOST_FLEX HOST_BISON HOST_GM4; do
  eval "val=\$$v"
  [ -n "$val" ] || say "note: $v was not found; the build will stop where it needs it"
done

# ------------------------------------------------- host compiler and codesign
# Fourth attempt: flex, bison and m4 are found now, the SETUP config parser gets as
# far as linking, and it stops on two more macOS assumptions:
#
#   make[5]: isysroot: No such file or directory
#   CODESIGN config
#   env: '/usr/bin/codesign': No such file or directory
#
# HOST_CC is another `$(XCRUN) -find clang` -- empty, so the recipe ran
# `isysroot / ... -o config *.o` with `isysroot` taken as the program. And
# HOST_CODESIGN is a literal /usr/bin/codesign, which only exists on macOS.
#
# codesign on a host tool is not signing anything that matters: it is macOS
# hardening its own binaries. The probe points it at `true`, which succeeds and does
# nothing, and says so in the log -- a stub is honest here, whereas a real codesign
# is impossible.
#
# The -isysroot and -mmacosx-version-min flags in that CFLAGS are macOS flags and
# still have to go; that is the next wall and is left to be measured rather than
# guessed at.
HOST_CC=$(find_tool clang gcc) || HOST_CC=
say "host cc: ${HOST_CC:-none}"

# ---------------------------------------------------------------- the attempt
# One target, one machine: debug, arm, and the closest machine configuration the
# Apple tree offers for a non-Apple SoC. The run is expected to stop; the point is
# where.
say "starting the build"
cd "$SRC"
# One warning per distinct failure is enough to read the log: -j4 interleaves the
# output and the same macOS flag is reported by every host tool at once.
set +e
make TARGET_CONFIGS="debug arm DEFAULT" \
     MEMORY_SIZE="$MEM_BYTES" \
     SYSCTL_HW_PHYSICALCPU="$CPUS" SYSCTL_HW_LOGICALCPU="$CPUS" \
     HOST_FLEX="$HOST_FLEX" HOST_BISON="$HOST_BISON" HOST_GM4="$HOST_GM4" \
     HOST_CC="$HOST_CC" HOST_CODESIGN=true \
     HOST_SDKROOT=/ HOST_OS_VERSION=0 \
     HOST_CODESIGN_ALLOCATE=true \
     SDKROOT=/ \
     OBJROOT="$IOS/build/obj" SYMROOT="$IOS/build/sym" DSTROOT="$IOS/build/dst" \
     MAKEJOBS=-j1 2>&1 | tee -a "$LOG" | grep -vE '^make\[[0-9]+\]: (Leaving|Entering)' | tail -60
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
