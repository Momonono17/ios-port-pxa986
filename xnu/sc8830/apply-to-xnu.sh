#!/bin/sh
# Put the SC8830 (SM-T113 goyavewifi) board into a checkout of darwin-on-arm/xnu.
set -e

XNU=${1:-.}
[ -d "$XNU/osfmk" ] || { echo "not an xnu tree: $XNU" >&2; exit 1; }

SRC=$(dirname "$0")

echo "1/5 machine_configuration: add the three SC8830 lines"
for k in debug development release; do
    grep -qx "$k arm sc8830" "$XNU/machine_configuration" 2>/dev/null || \
        printf '%s arm sc8830\n' "$k" >> "$XNU/machine_configuration"
done

echo "2/5 MakeInc.def: accept SC8830 as a machine configuration"
if ! grep -q "SC8830" "$XNU/makedefs/MakeInc.def"; then
    sed -i '/^[[:space:]]*OMAP3430_RX51 ARM_RVEB_V6/s/$/ SC8830/' "$XNU/makedefs/MakeInc.def"
fi

echo "3/5 PlatformConfigs.h: SC8830 is a Cortex-A7"
python3 - "$XNU/osfmk/arm/PlatformConfigs.h" <<'PY'
import sys
p = sys.argv[1]
s = open(p).read()
if 'BOARD_CONFIG_SC8830' not in s:
    anchor = '/* ARMv7 Cortex-A9 platforms. */'
    add = (anchor + '\n\n'
           '/* Spreadtrum SC8830 / SC7730S, the goyavewifi (SM-T113) board: quad Cortex-A7. */\n'
           '#ifdef BOARD_CONFIG_SC8830\n'
           '#define __ARM_PROCESSOR_CLASS_CORTEX_A7__\t\t1\n'
           '#define __ARM_PROCESSOR_CLASS_SPRD_A7__\t\t1\n'
           '#endif\n')
    s = s.replace(anchor, add, 1)
    open(p, 'w').write(s)
    print('PlatformConfigs.h: SC8830 added')
else:
    print('PlatformConfigs.h: already there')
PY

echo "4/5 MakeInc.def: SC8830 builds as armv7"
if ! grep -q "ARCH_FLAGS_ARM_SC8830" "$XNU/makedefs/MakeInc.def"; then
    sed -i '/^ARCH_FLAGS_ARM_IMX53/a ARCH_FLAGS_ARM_SC8830\t\t= -arch armv7' "$XNU/makedefs/MakeInc.def"
fi

echo "5/5 pexpert: register the platform expert"
cp "$SRC/pe_sc8830.c" "$XNU/pexpert/arm/pe_sc8830.c"
cp "$SRC/sc8830.h" "$XNU/pexpert/arm/sc8830.h"
cp "$SRC/board/sc8830_timebase.h" "$XNU/pexpert/arm/sc8830_timebase.h"
cp "$SRC/board/sc8830_timebase.c" "$XNU/pexpert/arm/sc8830_timebase.c"
grep -q "pe_sc8830.c" "$XNU/pexpert/conf/files.arm" || \
    printf 'pexpert/arm/pe_sc8830.c\t\tstandard\n' >> "$XNU/pexpert/conf/files.arm"

echo "done: TARGET_CONFIGS=\"debug arm sc8830\""
