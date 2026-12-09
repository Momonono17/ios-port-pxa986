#!/bin/bash
# Fetch Apple's public xnu 3248 (Darwin 15 / iOS 9.x) next to our Darwin 13 tree for the forward port.
# Public xnu-3248 has NO arm/arm64 machine layer (x86 only): our ARM layer comes from xnu-hd2.
set -euo pipefail
cd "${1:-$HOME/ios-port/src}"
[ -d xnu-3248 ] || git clone -q --depth 1 --branch xnu-3248.60.10 https://github.com/apple-oss-distributions/xnu xnu-3248
echo "xnu-3248 ready: $(pwd)/xnu-3248 ($(git -C xnu-3248 log -1 --format=%cd))"
