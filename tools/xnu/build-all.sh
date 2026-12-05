#!/bin/bash
# Build the PXA988 (Galaxy Tab 3 Lite) XNU kernel on Linux, from scratch, in a Codespace.
# Recipe, scripts and patches are from jakaco/goya-ios-port (used with the author's permission);
# only the install path was changed (IOS=$HOME/ios-port).  Takes a long time on the first run.
# Output: $IOS/build/xnu/obj/DEBUG_ARM_PXA988/mach_kernel
# NOT verified here: the first run in a Codespace may need fixes (report the last lines).
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
export IOS=${IOS:-$HOME/ios-port}
mkdir -p "$IOS/src" "$IOS/build" "$IOS/toolchain"

sudo apt-get update -qq
sudo apt-get install -y -qq clang-18 llvm-18 lld-18 libclang-18-dev git make cmake autoconf automake libtool \
  bison flex byacc python3 perl uuid-dev libssl-dev libxml2-dev zlib1g-dev libbsd-dev \
  libblocksruntime-dev libkqueue-dev libpthread-workqueue-dev ninja-build >/dev/null
sudo ln -sf /usr/bin/clang-18 /usr/local/bin/clang; sudo ln -sf /usr/bin/clang++-18 /usr/local/bin/clang++ || true

cd "$IOS/src"
if [ ! -d xnu-hd2 ]; then
  git clone -q https://github.com/Garysss123/xnu-hd2.git
  git -C xnu-hd2 checkout -q 8137aa25
  git -C xnu-hd2 apply --ignore-whitespace "$HERE/patches/xnu-hd2-linux-build.patch"
  git -C xnu-hd2 apply --ignore-whitespace "$HERE/patches/xnu-hd2-pxa988.patch"
fi
# The mirror lost the executable bit on the build scripts (newvers.pl, makesyscalls.sh, ...).
find xnu-hd2/xnu \( -name '*.sh' -o -name '*.pl' -o -name '*.py' -o -name '*.awk' -o -name doconf -o -name newvers \) -type f -exec chmod +x {} +
[ -d xnu-deps-linux ] || { git clone -q https://github.com/b-man/xnu-deps-linux.git; git -C xnu-deps-linux checkout -q 160882ea; }

for s in build-blocksruntime build-libdispatch build-cctools build-xnu-deps get-tcsh; do
  echo "=== $s"; bash "$HERE/scripts/$s.sh"
done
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

# Stamp whatever is already generated, then let make regenerate the rest.
if [ -d "$IOS/build/xnu/obj" ]; then
  while IFS= read -r f; do
    echo "stamping $f"
    perl "$IOS/src/xnu-hd2/xnu/config/newvers.pl" "$f" >/dev/null
  done < <(grep -rl '###KERNEL_' "$IOS/build/xnu" 2>/dev/null)
fi

# Anything still carrying a marker was generated in a way newvers.pl cannot stamp;
# drop it so make rebuilds it with perl present.
grep -rl '###KERNEL_' "$IOS/build/xnu" 2>/dev/null | xargs -r rm -f
echo "=== build-xnu debug pxa988"
bash "$HERE/scripts/build-xnu.sh" debug pxa988
ls -l "$IOS/build/xnu/obj/DEBUG_ARM_PXA988/mach_kernel"
