#!/bin/bash
# Build the PXA988 (Galaxy Tab 3 Lite) XNU kernel on Linux, from scratch, in a Codespace.
# Recipe, scripts and patches are from jakaco/goya-ios-port (used with the author's permission);
# only the install path was changed (IOS=$HOME/ios-port).  Takes a long time on the first run.
# Output: $IOS/build/xnu/obj/DEBUG_ARM_PXA988/mach_kernel  (debug, talks on the serial port)
#         $IOS/build/xnu/obj/RELEASE_ARM_PXA988/mach_kernel (release, when the second argument is `release`)
#
# Usage: build-all.sh [debug|release]
# Verified end to end on a GitHub runner (run 47510573147): Mach-O armv7, 8.3 MB,
# NOUNDEFS, PXA988 symbols present. Nothing here is verified on the tablet itself.
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
export IOS=${IOS:-$HOME/ios-port}
mkdir -p "$IOS/src" "$IOS/build" "$IOS/toolchain"

sudo apt-get update -qq
# Each package is installed on its own and a missing one is reported, not fatal:
# `apt-get install a b c` exits 100 for one unknown name and installs nothing at
# all, which is how libkqueue-dev and libpthread-workqueue-dev stopped a build on
# the first line. Neither is in Ubuntu 24.04 (the runner image), and neither is
# needed: the workqueue and kqueue sources come from xnu-deps-linux and are built
# here, so their system packages are optional.
PKGS="clang-18 llvm-18 lld-18 libclang-18-dev git make cmake autoconf automake libtool
      bison flex byacc python3 perl uuid-dev libssl-dev libxml2-dev zlib1g-dev libbsd-dev
      libblocksruntime-dev libkqueue-dev libpthread-workqueue-dev ninja-build"
missing=""
for p in $PKGS; do
  if ! sudo apt-get install -y -qq "$p" >/dev/null 2>&1; then missing="$missing $p"; fi
done
if [ -n "$missing" ]; then
  echo "=== not available here (optional):$missing"
fi
for p in clang-18 lld-18 bison flex perl python3 git make; do
  command -v "$p" >/dev/null || { echo "error: $p is required and did not install" >&2; exit 1; }
done
sudo ln -sf /usr/bin/clang-18 /usr/local/bin/clang; sudo ln -sf /usr/bin/clang++-18 /usr/local/bin/clang++ || true

cd "$IOS/src"
if [ ! -d xnu-hd2 ]; then
  git clone -q https://github.com/Garysss123/xnu-hd2.git
  git -C xnu-hd2 checkout -q 8137aa25
  git -C xnu-hd2 apply --ignore-whitespace "$HERE/patches/xnu-hd2-linux-build.patch"
  git -C xnu-hd2 apply --ignore-whitespace "$HERE/patches/xnu-hd2-pxa988.patch"
fi
# Patches added after the first clone: apply them to an existing tree too (skipped if already applied).
for pf in xnu-hd2-darwin15-syscalls xnu-hd2-bsd-init-trace xnu-hd2-darwin15-munge xnu-hd2-darwin15-numsysent xnu-hd2-trap-diag xnu-hd2-trap-recover xnu-hd2-trap-guards xnu-hd2-boot-replay xnu-hd2-boot-initmap xnu-hd2-mcache-diag xnu-hd2-maxcpus-min1 xnu-hd2-sdhc-diag xnu-hd2-sdhc-diag2 xnu-hd2-goya-power xnu-hd2-sctrace xnu-hd2-mtrace; do
  if git -C xnu-hd2 apply --ignore-whitespace --check "$HERE/patches/$pf.patch" 2>/dev/null; then
    git -C xnu-hd2 apply --ignore-whitespace "$HERE/patches/$pf.patch" && echo "=== applied $pf"
  fi
done
# xnu-hd2-trap-diag added the panic-time dump of far/recover; the next patch
# replaces that panic with the EFAULT the later armv7 kernel returns. Both are
# kept so a tree that already has trap-diag is repaired rather than left alone.
#
# The loop above skips a patch that is already applied, and it would also skip
# one that does not apply; a skipped recovery patch silently restores the panic,
# so say so here instead of booting a kernel that stops in the trap handler.
if ! grep -q 'pxa_kernel_map_recoveries' xnu-hd2/xnu/osfmk/arm/trap.c; then
  echo "error: xnu-hd2-trap-recover did not apply; the kernel would panic on a" >&2
  echo "       kernel-map copyin. Check that xnu-hd2-trap-diag applied first." >&2
  exit 1
fi
if ! grep -q 'thread->map == VM_MAP_NULL' xnu-hd2/xnu/osfmk/arm/trap.c; then
  echo "error: xnu-hd2-trap-guards did not apply; the PXA988 user-copy" >&2
  echo "       diagnostics could fault again from a kernel-map thread." >&2
  exit 1
fi
if ! grep -q 'pxa988_replay_prev_log' xnu-hd2/xnu/pexpert/arm/pe_pxa988.c ||
   ! grep -q 'GOYALOG_LAST_MAGIC' xnu-hd2/xnu/pexpert/arm/pe_pxa988.c; then
  echo "error: xnu-hd2-boot-replay did not apply; the next panic would not be" >&2
  echo "       shown on the screen." >&2
  exit 1
fi
if ! grep -q 'swap_task_map(p->task, current_thread()' xnu-hd2/xnu/bsd/kern/kern_exec.c ||
   ! grep -q 'pxa988_log_boot_done' xnu-hd2/xnu/bsd/kern/kern_exec.c; then
  echo "error: xnu-hd2-boot-initmap did not apply; a stale init thread map or" >&2
  echo "       a missing BOOT_DONE marker would stop the boot." >&2
  exit 1
fi
# The mirror lost the executable bit on the build scripts (newvers.pl, makesyscalls.sh, ...).
find xnu-hd2/xnu \( -name '*.sh' -o -name '*.pl' -o -name '*.py' -o -name '*.awk' -o -name doconf -o -name newvers \) -type f -exec chmod +x {} +
[ -d xnu-deps-linux ] || { git clone -q https://github.com/b-man/xnu-deps-linux.git; git -C xnu-deps-linux checkout -q 160882ea; }

# The host tools take ~15 minutes and do not depend on the kernel at all. A second
# run in the same Codespace would rebuild them for nothing, so they are skipped when
# their outputs are already in the toolchain -- unless FORCE_DEPS=1, which is what
# to use when a tool itself looks broken.
need_deps=1
if [ "${FORCE_DEPS:-0}" != 1 ] && [ -x "$IOS/toolchain/libexec/migcom" ] &&
   [ -x "$IOS/toolchain/bin/arm-apple-darwin11-ld" ] && [ -x "$IOS/toolchain/bin/tcsh" ]; then
  need_deps=0
  echo "=== host tools already built in $IOS/toolchain (FORCE_DEPS=1 to redo them)"
fi
if [ "$need_deps" = 1 ]; then
  for s in build-blocksruntime build-libdispatch build-cctools build-xnu-deps get-tcsh; do
    echo "=== $s"; bash "$HERE/scripts/$s.sh"
  done
fi
# A generated file whose stamping did not happen still carries its ###KERNEL_...###
# markers, and the C compiler then stops at "'##' cannot appear at start of macro
# expansion" -- in libkern/version.h, at VERSION_MAJOR and its neighbours.
#
# The cause is a missing perl, not a bad template: newvers.pl stamps the template,
# and it has to run *before* the compile reads the header. Deleting the generated
# file is the right response only once perl is there to regenerate it, so check
# that first and say so plainly, rather than deleting and rebuilding the same
# broken header in a loop.
if ! command -v perl >/dev/null 2>&1; then
  echo "error: perl is missing, and newvers.pl needs it to stamp libkern/version.h." >&2
  echo "       install it (sudo apt-get install -y perl) and run this script again." >&2
  exit 1
fi

# The header that carries the markers is EXPORT_HDRS/libkern/libkern/version.h, and
# it is produced by a rule that runs newvers.pl over the template. A first run
# without perl leaves it unstamped, and because make compares timestamps it then
# counts as up to date: the rule never runs again, so the file is never repaired.
# Deleting it is what makes make run the rule -- and this time newvers.pl finds perl.
stale=$(grep -rl '###KERNEL_' "$IOS/build/xnu" 2>/dev/null || true)
if [ -n "$stale" ]; then
  echo "=== dropping $(printf '%s\n' "$stale" | wc -l) stale generated file(s)"
  printf '%s\n' "$stale" | xargs -r rm -f
fi
# And prove it, before the long build rather than at the end of it: one stamped
# header, read back.
if ! grep -q 'VERSION_MAJOR[[:space:]]*[0-9]' "$IOS/build/xnu/obj/EXPORT_HDRS/libkern/libkern/version.h" 2>/dev/null; then
  if [ -f "$IOS/build/xnu/obj/EXPORT_HDRS/libkern/libkern/version.h" ]; then
    echo "error: libkern/version.h is still unstamped after the cleanup:" >&2
    grep -n 'KERNEL_VERSION' "$IOS/build/xnu/obj/EXPORT_HDRS/libkern/libkern/version.h" | head -3 >&2
    echo "       newvers.pl did not run. Check that $IOS/src/xnu-hd2/xnu/config/newvers.pl is executable." >&2
    exit 1
  fi
  # Not generated yet: the build will make it, with perl present this time.
  echo "=== libkern/version.h not generated yet, the build will make it"
fi
# debug or release. The kernel configuration is part of the object directory name,
# so the two builds sit side by side and switching does not throw the other away.
CFG=${1:-debug}
case "$CFG" in debug|release) ;; *) echo "error: configuration must be debug or release, not '$CFG'" >&2; exit 1;; esac
echo "=== build-xnu $CFG pxa988"
bash "$HERE/scripts/build-xnu.sh" "$CFG" pxa988
K="$IOS/build/xnu/obj/$(echo "$CFG" | tr 'a-z' 'A-Z')_ARM_PXA988/mach_kernel"
[ -f "$K" ] || { echo "error: no kernel at $K" >&2; exit 1; }
ls -l "$K"
