#!/bin/sh
# Put the PXA988 board into a checkout of apple-oss-distributions/xnu (Darwin 21).
#
# The Linux probe (run 47573626733) never got this far: it stopped at 'libc.h'
# file not found, which is the macOS SDK. So this script has NOT been run against a
# working build yet, and it says so rather than implying otherwise. What it does is
# mechanical and reviewable: five edits, each one printed as it is made, and a
# verification pass that reads back what it wrote.
#
# A board in this tree is five things:
#
#   1. it is a machine configuration          makedefs/MakeInc.def
#   2. it has arch flags                      makedefs/MakeInc.def
#   3. its machine flags name the board       makedefs/MakeInc.def  (-DBOARD_CONFIG_...)
#   4. pexpert/pexpert/arm/board_config.h     the board declares its timebase class
#   5. pexpert/arm/pe_identify_machine.c      the timebase is selected for it
#
# Usage: apply-to-xnu.sh <path to xnu tree>
set -e

XNU=${1:-.}
[ -d "$XNU/osfmk" ] || { echo "not an xnu tree: $XNU" >&2; exit 1; }
SRC=$(dirname "$0")

say() { echo "=== $*"; }

# ---------------------------------------------------------------- 1 and 2 and 3
say "MakeInc.def: SUPPORTED_ARM_MACHINE_CONFIGS gains PXA988"
# The list is a plain make variable. It currently reads 'NONE' for arm -- this
# tree builds arm64 in the open source -- so NONE has to go when the first real
# arm board is added, otherwise the build rejects 'debug arm PXA988' as unknown.
if grep -q '^SUPPORTED_ARM_MACHINE_CONFIGS = NONE' "$XNU/makedefs/MakeInc.def"; then
    sed -i 's/^SUPPORTED_ARM_MACHINE_CONFIGS = NONE$/SUPPORTED_ARM_MACHINE_CONFIGS = PXA988/' \
        "$XNU/makedefs/MakeInc.def"
elif ! grep -q '^SUPPORTED_ARM_MACHINE_CONFIGS.*PXA988' "$XNU/makedefs/MakeInc.def"; then
    sed -i 's/^\(SUPPORTED_ARM_MACHINE_CONFIGS = .*\)$/\1 PXA988/' "$XNU/makedefs/MakeInc.def"
fi
grep -n '^SUPPORTED_ARM_MACHINE_CONFIGS' "$XNU/makedefs/MakeInc.def"

say "MakeInc.def: MACHINE_FLAGS_ARM_PXA988"
# CFLAGS and SFLAGS both read $($(addsuffix $(CURRENT_MACHINE_CONFIG),MACHINE_FLAGS_$(CURRENT_ARCH_CONFIG)_)),
# so this variable is how a machine configuration gets a -D. Without it nothing
# defines BOARD_CONFIG_PXA988 and board_config.h never takes effect.
if ! grep -q '^MACHINE_FLAGS_ARM_PXA988' "$XNU/makedefs/MakeInc.def"; then
    # Insert after the last MACHINE_FLAGS_ARM64_ line, so the ARM and ARM64
    # blocks stay adjacent and the file keeps its shape.
    LAST=$(grep -n '^MACHINE_FLAGS_ARM64_' "$XNU/makedefs/MakeInc.def" | tail -1 | cut -d: -f1)
    [ -n "$LAST" ] || { echo "cannot find the MACHINE_FLAGS_ARM64 block" >&2; exit 1; }
    sed -i "${LAST}a\\
MACHINE_FLAGS_ARM_PXA988 = -DBOARD_CONFIG_PXA988					-mcpu=cortex-a9 -march=armv7-a" \
        "$XNU/makedefs/MakeInc.def"
fi
grep -n '^MACHINE_FLAGS_ARM_PXA988' "$XNU/makedefs/MakeInc.def"

say "MakeInc.def: ARCH_FLAGS_ARM resolves to armv7 for PXA988"
# ARCH_FLAGS_ARM = -arch $(ARCH_STRING_FOR_CURRENT_MACHINE_CONFIG), and that string
# comes from EMBEDDED_DEVICE_MAP on a real Apple build or from the arch name
# otherwise. Naming it explicitly means a build without Apple's device map still
# targets armv7 instead of falling through to UNKNOWN.
if ! grep -q '^ARCH_STRING_FOR_CURRENT_MACHINE_CONFIG_PXA988' "$XNU/makedefs/MakeInc.def"; then
    LAST=$(grep -n '^MACHINE_FLAGS_ARM_PXA988' "$XNU/makedefs/MakeInc.def" | cut -d: -f1)
    sed -i "${LAST}a\\
ARCH_STRING_FOR_CURRENT_MACHINE_CONFIG_PXA988 = armv7" "$XNU/makedefs/MakeInc.def"
fi
grep -n '^ARCH_STRING_FOR_CURRENT_MACHINE_CONFIG_PXA988' "$XNU/makedefs/MakeInc.def"

# ---------------------------------------------------------------- 4
say "pexpert/pexpert/arm/board_config.h: the board declares itself"
# Upstream this file is empty (a guard and nothing else). It is overwritten with
# ours, because a board file is exactly what this header is for -- there is one
# header and one board per build, which is why Apple's tree ships it empty.
cp "$SRC/board/board_config.h" "$XNU/pexpert/pexpert/arm/board_config.h"
cp "$SRC/board/pxa988_timebase.h" "$XNU/pexpert/pexpert/arm/pxa988_timebase.h"
say "board_config.h: $(grep -c . "$XNU/pexpert/pexpert/arm/board_config.h") non-empty lines"

# ---------------------------------------------------------------- 5
say "pe_identify_machine.c: a timebase for the PXA988"
PE="$XNU/pexpert/arm/pe_identify_machine.c"
if ! grep -q 'ARM_BOARD_CLASS_PXA988' "$PE"; then
    # The declarations, next to the T8002 ones they are modelled on.
    python3 - "$PE" <<'PY'
import sys
p = sys.argv[1]
s = open(p).read()
anchor = '#endif /* defined(ARM_BOARD_CLASS_T8002) */\n'
assert anchor in s, 'the T8002 block is not where it was'
add = anchor + '''
#if defined(ARM_BOARD_CLASS_PXA988)
/*
 * The PXA988 has no AIC: its interrupt controller is the Cortex-A9 GIC and its
 * decrementer is the MPcore private timer, so the FIQ handler is the generic one
 * from osfmk/arm/locore.s and only the decrementer is board-specific.
 * Declared in pexpert/pexpert/arm/pxa988_timebase.h, defined in
 * xnu/pxa988/board/pxa988_timebase.c.
 */
static struct tbd_ops    pxa988_funcs = {&fleh_fiq_generic, &pxa988_get_decrementer, &pxa988_set_decrementer};
#endif /* defined(ARM_BOARD_CLASS_PXA988) */
'''
s = s.replace(anchor, add, 1)

# The selection, in the same if-chain as the T8002 case.
sel_anchor = '''#if defined(__arm64__)
	tbd_funcs = &empty_funcs;
#else
	return 0;
#endif'''
assert sel_anchor in s, 'the arm64/else branch is not where it was'
sel_add = '''#if defined(ARM_BOARD_CLASS_PXA988)
	if (!strcmp(gPESoCDeviceType, "pxa988-io")) {
		/*
		 * eoi_addr stays 0: the GIC's end-of-interrupt is a write to the
		 * CPU interface the GIC code already has mapped, not a magic
		 * address the timebase carries, which is what the AIC needs.
		 */
		tbd_funcs = &pxa988_funcs;
	} else
#endif /* ARM_BOARD_CLASS_PXA988 */
#if defined(__arm64__)
	tbd_funcs = &empty_funcs;
#else
	return 0;
#endif'''
s = s.replace(sel_anchor, sel_add, 1)
open(p, 'w').write(s)
print('pe_identify_machine.c: declarations and selection inserted')
PY
else
    say "pe_identify_machine.c: already there"
fi
grep -n 'ARM_BOARD_CLASS_PXA988' "$PE"

# ---------------------------------------------------------------- read back
say "verification: what the tree now says about PXA988"
for f in makedefs/MakeInc.def pexpert/pexpert/arm/board_config.h pexpert/arm/pe_identify_machine.c; do
    n=$(grep -ci 'pxa988' "$XNU/$f" 2>/dev/null || echo 0)
    say "  $f: $n mention(s)"
done
say "done. Not yet built: the build needs the macOS SDK (see notes/darwin-15-build.md)."
