#!/bin/sh
# Run the installer from a plain busybox shell (postmarketOS recovery), no Android recovery needed:
#   sh install.sh /path/to/goya-ios-installer.zip [reboot]
# Same code as the TWRP zip. The zip may sit on the card (update mode); to erase the card it has to be
# on the tablet's internal storage.
ZIP=${1:?usage: sh install.sh goya-ios-installer.zip [reboot]}
[ -f "$ZIP" ] || { echo "no such file: $ZIP"; exit 1; }
[ "$2" = reboot ] && export GOYA_REBOOT=1
unzip -p "$ZIP" META-INF/com/google/android/update-binary > /tmp/goya-ub || { echo "cannot read the zip"; exit 1; }
exec sh /tmp/goya-ub 1 1 "$ZIP"
