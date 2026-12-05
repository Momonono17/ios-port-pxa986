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
grep -q "Done" $T/o3; echo "update on prepared card: ok"
# 3b. rootfs streamed from the zip + boot image flashed last
mkdir -p $T/z/rootfs $T/z/boot
printf 'HFSPLUS-TEST-ROOT%.0s' 1 2 3 > $T/z/root.raw
gzip -c $T/z/root.raw > $T/z/rootfs/root.hfs.gz
{ printf 'ANDROID!'; head -c 4000 /dev/urandom; } > $T/z/boot/boot.img
( cd $T/z && python3 -c "
import zipfile
z=zipfile.ZipFile('$T/t.zip','w')
z.write('rootfs/root.hfs.gz'); z.write('boot/boot.img')" )
mkdir -p $T/w && ( cd $T/w && unzip -qo $T/t.zip -x 'rootfs/*' )
: > $T/kernel.part
GOYA_TEST=1 GOYA_SD=$IMG GOYA_ZIPDIR=$T/w GOYA_BOOT_DEV=$T/kernel.part sh "$U" 1 1 $T/t.zip >$T/o4 2>&1 || { cat $T/o4; exit 1; }
cmp -n $(stat -c %s $T/z/root.raw) $T/z/root.raw $IMG.p2 && echo "rootfs streamed to p2: ok"
cmp $T/z/boot/boot.img $T/kernel.part && echo "boot image flashed and verified: ok"
# a bad boot image must be refused and flash nothing
printf 'NOTBOOT!' > $T/w/boot/boot.img; : > $T/kernel2.part
if GOYA_TEST=1 GOYA_SD=$IMG GOYA_ZIPDIR=$T/w GOYA_BOOT_DEV=$T/kernel2.part sh "$U" 1 1 x >/dev/null 2>&1; then echo "FAIL: bad boot image flashed"; exit 1; fi
[ ! -s $T/kernel2.part ] && echo "bad boot image refused: ok"
# 4. internal storage is refused
if GOYA_TEST=1 GOYA_SD=$T/mmcblk0.img sh "$U" 1 1 x >/dev/null 2>&1; then echo "FAIL: mmcblk0"; exit 1; fi
echo "all installer checks passed"; rm -rf "$T"
