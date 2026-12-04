#!/bin/sh
# Runs update-binary against a sparse file standing in for mmcblk1.
set -e
U=$(cd "$(dirname "$0")/.." && pwd)/zip-src/META-INF/com/google/android/update-binary
T=$(mktemp -d); IMG=$T/sd.img
truncate -s 9G "$IMG"
check_mbr() { python3 - "$IMG" <<'PY'
import sys,struct
d=open(sys.argv[1],'rb').read(512)
assert d[510:512]==b'\x55\xaa'
def e(n):
    b=d[446+16*n:462+16*n]; return b[4],struct.unpack('<II',b[8:16])
assert e(0)==(0x0c,(8192,4194304)),e(0)
assert e(1)==(0xaf,(4202496,4194304)),e(1)
assert e(2)==(0xda,(16777216,131072)),e(2)
assert e(3)[0]==0
print('MBR ok')
PY
}
# 1. blank card, no marker -> must refuse and leave the card untouched
if GOYA_TEST=1 GOYA_SD=$IMG GOYA_ZIPDIR=$T sh "$U" 1 1 x >$T/o1 2>&1; then echo "FAIL: erased without marker"; exit 1; fi
grep -q GOYA_ERASE_ME $T/o1
[ "$(head -c 512 "$IMG" | od -An -v -tx1 | tr -d ' \n' | tr -d 0)" = "" ] || { echo "FAIL: card touched"; exit 1; }
echo "refuses without marker: ok"
# 2. with marker -> layout written
GOYA_TEST=1 GOYA_ERASE=1 GOYA_SD=$IMG GOYA_ZIPDIR=$T sh "$U" 1 1 x >$T/o2 2>&1
check_mbr
# 3. second run on a prepared card -> no erase needed, still ok
GOYA_TEST=1 GOYA_SD=$IMG GOYA_ZIPDIR=$T sh "$U" 1 1 x >$T/o3 2>&1
grep -q "Only the SD card" $T/o3; echo "update on prepared card: ok"
# 4. internal storage is refused
if GOYA_TEST=1 GOYA_SD=$T/mmcblk0.img sh "$U" 1 1 x >/dev/null 2>&1; then echo "FAIL: mmcblk0"; exit 1; fi
echo "all installer checks passed"; rm -rf "$T"
