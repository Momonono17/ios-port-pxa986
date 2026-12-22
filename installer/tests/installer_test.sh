#!/bin/sh
# Runs update-binary against a sparse file standing in for mmcblk1.
set -e
U=$(cd "$(dirname "$0")/.." && pwd)/zip-src/META-INF/com/google/android/update-binary
T=$(mktemp -d); IMG=$T/sd.img
truncate -s 9G "$IMG"
# One python process per check, fed by a pipe rather than a heredoc: a heredoc
# inside a shell function reads the function's own source as stdin when it is
# called from a loop, and the error it gives ("MemoryError") says nothing about
# that.
check_mbr() { python3 -c '
import sys,struct
d=open(sys.argv[1],"rb").read(512)
assert d[510:512]==b"\x55\xaa"
def e(n):
    b=d[446+16*n:462+16*n]; return b[4],struct.unpack("<II",b[8:16])
assert e(0)==(0x0c,(8192,4194304)),e(0)
sect=int(sys.argv[3])
p2=min((sect-4202496-131072)//2048*2048,67108864)
assert e(1)==(0xaf,(4202496,p2)),e(1)
assert e(2)==(0xda,(4202496+p2,131072)),e(2)
assert e(3)[0]==0
print(sys.argv[2]+": MBR ok")
' "$1" "$2" "$3"
}
# 1. blank card, no marker -> must refuse and leave the card untouched
if GOYA_TEST=1 GOYA_SD=$IMG GOYA_ZIPDIR=$T sh "$U" 1 1 x >$T/o1 2>&1; then echo "FAIL: erased without marker"; exit 1; fi
grep -q GOYA_ERASE_ME $T/o1
[ "$(head -c 512 "$IMG" | od -An -v -tx1 | tr -d ' \n' | tr -d 0)" = "" ] || { echo "FAIL: card touched"; exit 1; }
echo "refuses without marker: ok"
# 2. with marker -> layout written
GOYA_TEST=1 GOYA_ERASE=1 GOYA_SD=$IMG GOYA_ZIPDIR=$T sh "$U" 1 1 x >$T/o2 2>&1
check_mbr "$IMG" "9 GiB card" $((9*1024*1024*1024/512))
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
# 3c. real card sizes: a card sold as 8 GB is not 8 GiB, and the installer used
# to demand the 8 GiB mark, so it refused cards it could use. 7.36 GiB (15 073 280
# sectors, a typical "8 GB" card) and exactly 8 000 000 000 bytes must both pass,
# and the MBR must still be the same three partitions.
for SIZE in 7360M 8000000000 ; do
  IMG2=$T/sd-$SIZE.img
  # truncate, not head: the installer reads the size, it never reads the whole card
  truncate -s $SIZE $IMG2
  GOYA_TEST=1 GOYA_ERASE=1 GOYA_SD=$IMG2 GOYA_ZIPDIR=$T sh "$U" 1 1 x >$T/o-size 2>&1 \
    || { echo "FAIL: a $SIZE card was refused"; cat $T/o-size; exit 1; }
  check_mbr "$IMG2" "$SIZE" $(( $(stat -c %s "$IMG2") / 512 ))
  echo "$SIZE card accepted: ok"
done
# 3d. a card below the three partitions is refused, and says the real size
truncate -s 4G $T/small.img
if GOYA_TEST=1 GOYA_ERASE=1 GOYA_SD=$T/small.img GOYA_ZIPDIR=$T sh "$U" 1 1 x >$T/o5 2>&1; then
  echo "FAIL: a 4 GiB card was accepted"; exit 1
fi
grep -q "card too small: 4096 MiB, need 7236 MiB" $T/o5 || { cat $T/o5; echo "FAIL: size message"; exit 1; }
echo "too-small card refused with its real size: ok"
# 4. internal storage is refused
if GOYA_TEST=1 GOYA_SD=$T/mmcblk0.img sh "$U" 1 1 x >/dev/null 2>&1; then echo "FAIL: mmcblk0"; exit 1; fi
echo "all installer checks passed"; rm -rf "$T"
