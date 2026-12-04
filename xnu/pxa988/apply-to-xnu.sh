#!/bin/sh
# Put the PXA988 board into a checkout of darwin-on-arm/xnu.
#
# darwin-on-arm/xnu already has osfmk/arm and a set of boards. A new board needs
# exactly four things, and this script does all four so the patch is reviewable
# rather than a mystery: the machine configuration is listed, the platform
# expert is registered, the board's Cortex-A9 class is declared, and the source
# is in the file list.
set -e

XNU=${1:-.}
[ -d "$XNU/osfmk" ] || { echo "not an xnu tree: $XNU" >&2; exit 1; }

SRC=$(dirname "$0")

echo "1/5 machine_configuration: add the three PXA988 lines"
for k in debug development release; do
    grep -qx "$k arm pxa988" "$XNU/machine_configuration" 2>/dev/null || \
        printf '%s arm pxa988\n' "$k" >> "$XNU/machine_configuration"
done

echo "2/5 MakeInc.def: accept PXA988 as a machine configuration"
# The list wraps onto a second line with a backslash continuation. Appending to
# the second line keeps the continuation intact: putting PXA988 after the
# backslash escapes the space instead, and the list then ends with a single
# token "\\ PXA988".
if ! grep -q "PXA988" "$XNU/makedefs/MakeInc.def"; then
    sed -i '/^[[:space:]]*OMAP3430_RX51 ARM_RVEB_V6/s/$/ PXA988/' "$XNU/makedefs/MakeInc.def"
fi
sed -n '/SUPPORTED_ARM_MACHINE_CONFIGS/,+1p' "$XNU/makedefs/MakeInc.def"

echo "3/5 PlatformConfigs.h: PXA988 is a Cortex-A9"
python3 - "$XNU/osfmk/arm/PlatformConfigs.h" <<'PY'
import sys
p = sys.argv[1]
s = open(p).read()
if 'BOARD_CONFIG_PXA988' not in s:
    anchor = '/* ARMv7 Cortex-A9 platforms. */'
    add = (anchor + '\n\n'
           '/* Marvell PXA988 / PXA986, the goyawifi board: a dual Cortex-A9. */\n'
           '#ifdef BOARD_CONFIG_PXA988\n'
           '#define __ARM_PROCESSOR_CLASS_CORTEX_A9__\t\t1\n'
           '#define __ARM_PROCESSOR_CLASS_MARVELL_A9__\t\t1\n'
           '#endif\n')
    s = s.replace(anchor, add, 1)
    open(p, 'w').write(s)
    print('PlatformConfigs.h: PXA988 added')
else:
    print('PlatformConfigs.h: already there')
PY

echo "4/5 MakeInc.def: PXA988 builds as armv7"
# ARCH_FLAGS_ARM is looked up per machine configuration. Without an entry the
# flags are empty, and then CFLAGS_ARM omits -mthumb and, more importantly,
# nothing tells the tree the target is little endian: OSTypes.h stops at
# "#error Unknown endianess".
if ! grep -q "ARCH_FLAGS_ARM_PXA988" "$XNU/makedefs/MakeInc.def"; then
    sed -i '/^ARCH_FLAGS_ARM_IMX53/a ARCH_FLAGS_ARM_PXA988\t\t= -arch armv7' "$XNU/makedefs/MakeInc.def"
fi
grep -n "ARCH_FLAGS_ARM_PXA988" "$XNU/makedefs/MakeInc.def"

echo "5/5 pexpert: register the platform expert"
cp "$SRC/pe_pxa988.c" "$XNU/pexpert/arm/pe_pxa988.c"
cp "$SRC/pxa988.h" "$XNU/pexpert/arm/pxa988.h"
grep -q "pe_pxa988.c" "$XNU/pexpert/conf/files.arm" || \
    printf 'pexpert/arm/pe_pxa988.c\t\tstandard\n' >> "$XNU/pexpert/conf/files.arm"

echo "done: TARGET_CONFIGS=\"debug arm pxa988\""
