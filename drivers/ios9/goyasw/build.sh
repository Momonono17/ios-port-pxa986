#!/bin/bash
# Builds GoyaSW.bundle (armv7 dylib + Info.plist) and, if build/ios9/rootfs.hfs exists, copies it in.
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd); ROOT=$(cd "$HERE/../../.." && pwd)
IOS=${IOS:-$HOME/ios-port}; LD=$IOS/toolchain/bin/arm-apple-darwin11-ld
[ -x "$LD" ] || { echo "ld64 introuvable ($LD) : lance d'abord tools/xnu/scripts/build-cctools.sh"; exit 1; }
"$HERE/gen.sh"
OUT=$HERE/out/GoyaSW.bundle; rm -rf "$HERE/out"; mkdir -p "$OUT"
CF="-target armv7-apple-ios9.0 -O2 -ffreestanding -nostdinc -fno-builtin"
# fake libSystem, link-time only (runtime uses the real /usr/lib/libSystem.B.dylib)
cat > "$HERE/out/fakesys.c" <<'F'
int open(const char*p,int f,...){return -1;} long write(int fd,const void*b,unsigned long n){return -1;} int close(int fd){return -1;}
F
clang $CF -c "$HERE/out/fakesys.c" -o "$HERE/out/fakesys.o"
"$LD" -arch armv7 -dylib -ios_version_min 9.0 -install_name /usr/lib/libSystem.B.dylib -no_uuid \
   -no_warn_inits "$HERE/out/fakesys.o" -o "$HERE/out/libSystem.dylib" 2>&1 | grep -v "^ld: warning" || true
clang $CF -c "$HERE/goyasw.c" -o "$HERE/out/goyasw.o"
"$LD" -arch armv7 -dylib -ios_version_min 9.0 -install_name /System/Library/Extensions/GoyaSW.bundle/GoyaSW \
   -no_uuid -no_warn_inits -L"$HERE/out" -lSystem "$HERE/out/goyasw.o" -o "$OUT/GoyaSW" 2>&1 | grep -v "^ld: warning" || true
[ -f "$OUT/GoyaSW" ] || { echo "ERREUR: lien échoué (voir ci-dessus)"; exit 1; }
cp "$HERE/Info.plist" "$OUT/Info.plist"
echo "OK: $OUT"; file "$OUT/GoyaSW" 2>/dev/null || true
R=$ROOT/build/ios9; H=$R/tools/hfsplus
if [ -f "$R/rootfs.hfs" ] && [ -x "$H" ]; then
  E=/System/Library/Extensions/GoyaSW.bundle
  "$H" "$R/rootfs.hfs" mkdir $E 2>/dev/null || true
  "$H" "$R/rootfs.hfs" add "$OUT/GoyaSW" $E/GoyaSW
  "$H" "$R/rootfs.hfs" add "$OUT/Info.plist" $E/Info.plist
  echo "copié dans rootfs.hfs"
fi
