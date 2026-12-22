#!/bin/bash
# Unpack Ubuntu's tcsh into the toolchain (no root). XNU's SETUP/config/doconf is a tcsh script.
set -euo pipefail
T=${IOS:-$HOME/ios-port}/toolchain
D=${IOS:-$HOME/ios-port}/build/debs
mkdir -p $D && cd $D
# `apt-get download` fetches the .deb without needing root; plain `apt-get` would
# ask for a password that CI does not have, and the script died there.
apt-get download tcsh || { echo "error: apt-get download tcsh failed (no such package here?)" >&2; exit 1; }
rm -rf $D/tcsh-root
dpkg-deb -x tcsh_*.deb $D/tcsh-root
# Ubuntu installs tcsh at /usr/bin/tcsh and leaves /bin/tcsh to the "usrmerge"
# symlink, which is not inside the package: unpacking it alone gives no bin/tcsh.
# Take it from wherever it landed instead of assuming one path.
BIN=$(find $D/tcsh-root -path '*/bin/tcsh' -type f | head -1)   # not /usr/share/menu/tcsh, a text file with the same name
[ -n "$BIN" ] || { echo "error: no tcsh binary inside the downloaded package" >&2; find $D/tcsh-root -type f | head >&2; exit 1; }
install -m 755 "$BIN" $T/bin/tcsh
$T/bin/tcsh -c 'echo tcsh ok: $version' | cut -c1-60
