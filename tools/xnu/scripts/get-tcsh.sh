#!/bin/bash
# Unpack Ubuntu's tcsh into the toolchain (no root). XNU's SETUP/config/doconf is a tcsh script.
set -euo pipefail
T=${IOS:-$HOME/ios-port}/toolchain
D=${IOS:-$HOME/ios-port}/build/debs
mkdir -p $D && cd $D
# `apt-get download` fetches the .deb without needing root; plain `apt-get` would
# ask for a password that CI does not have, and the script died there.
apt-get download tcsh || { echo "error: apt-get download tcsh failed (no such package here?)" >&2; exit 1; }
dpkg-deb -x tcsh_*.deb $D/tcsh-root
install -m 755 $D/tcsh-root/bin/tcsh $T/bin/tcsh
$T/bin/tcsh -c 'echo tcsh ok: $version' | cut -c1-60
