#!/bin/bash
# Graft our ARM machine layer (from patched xnu-hd2, Darwin 13) onto Apple's xnu-3248 (Darwin 15).
# usage: graft.sh <xnu-hd2/xnu (patches applied)> <xnu-3248 checkout> <out tree>
set -euo pipefail
HD2=${1:?hd2 xnu dir}; X15=${2:?xnu-3248 dir}; OUT=${3:?output dir}
rm -rf "$OUT"; mkdir -p "$OUT"; cp -a "$X15/." "$OUT/"; rm -rf "$OUT/.git"
cp_rel() { for p in "$@"; do [ -e "$HD2/$p" ] || continue; mkdir -p "$OUT/$(dirname "$p")"; rm -rf "$OUT/$p"; cp -a "$HD2/$p" "$OUT/$p"; echo "  + $p"; done; }
echo "ARM machine layer"
cp_rel osfmk/arm osfmk/kdp/ml/arm pexpert/arm bsd/dev/arm iokit/Drivers/KernelBuiltIn/ARM
# arch-named headers/config next to the x86 ones (machine/*.h dispatch, conf Makefile/files/MASTER per arch)
( cd "$HD2" && find . -path ./.git -prune -o \( -iname '*arm*' -o -iname '*pxa*' -o -iname '*goya*' -o -iname '*ios7*' \) -type f -print ) | sed 's|^\./||' | while read f; do
  case "$f" in osfmk/arm/*|osfmk/kdp/ml/arm/*|pexpert/arm/*|bsd/dev/arm/*|iokit/Drivers/KernelBuiltIn/ARM/*|osfmk/arm64/*) continue;; esac
  [ -e "$OUT/$f" ] && continue; cp_rel "$f"; done
echo "machine dispatch headers (x86 -> arm): files in hd2 machine dirs missing in 3248"
for d in osfmk/machine bsd/machine libkern/machine bsd/dev/machine; do
  [ -d "$HD2/$d" ] || continue; mkdir -p "$OUT/$d"
  for f in "$HD2/$d"/*; do b=$(basename "$f"); [ -e "$OUT/$d/$b" ] || { cp -a "$f" "$OUT/$d/$b"; echo "  + $d/$b"; }; done
done
echo "files in 3248 that still mention only i386/x86_64 (arm branch to add):"
grep -rlE "__i386__|__x86_64__" "$OUT/osfmk/kern" "$OUT/osfmk/vm" "$OUT/osfmk/ipc" "$OUT/bsd/kern" "$OUT/libkern" 2>/dev/null | sed "s|$OUT/||" | sort > "$OUT/../graft-todo.txt" || true
wc -l < "$OUT/../graft-todo.txt"
echo "done: $OUT (todo list: $(dirname "$OUT")/graft-todo.txt)"
