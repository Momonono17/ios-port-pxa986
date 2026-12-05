#!/bin/sh
# Run the installer from a plain busybox shell (postmarketOS recovery), no Android recovery needed:
#   sh install.sh /path/to/goya-ios-installer.zip [reboot] [erase]
#   'erase' = format the card without the GOYA_ERASE_ME marker (ERASES EVERYTHING on mmcblk1)
# Same code as the TWRP zip. The zip may sit on the card (update mode); to erase the card it has to be
# on the tablet's internal storage.
ZIP=${1:?usage: sh install.sh goya-ios-installer.zip [reboot] [erase]}
[ -f "$ZIP" ] || { echo "no such file: $ZIP"; exit 1; }
for a in "$2" "$3"; do [ "$a" = reboot ] && export GOYA_REBOOT=1; [ "$a" = erase ] && export GOYA_FORCE_ERASE=1; done
unzip -p "$ZIP" META-INF/com/google/android/update-binary > /tmp/goya-ub || { echo "cannot read the zip"; exit 1; }
exec sh /tmp/goya-ub 1 1 "$ZIP"
