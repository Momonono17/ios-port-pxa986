# XNU for the PXA988 (SM-T110), built from source

Scripts and patches come from jakaco/goya-ios-port (used with the author's permission; only the install
path was changed). `build-all.sh` clones xnu-hd2 and the host tools at pinned commits, applies
`patches/xnu-hd2-linux-build.patch` and `patches/xnu-hd2-pxa988.patch`, builds the Mach-O toolchain and
the kernel for `debug arm pxa988`. The pxa988 patch already holds the Goya display, touch, SD host, AMFI and
key-store drivers for the iOS 7 compatibility mode.

This builds a **Darwin 13** kernel (iOS 6/7 userland). iOS 9 needs the Darwin 15 additions listed in
`notes/ios9-gap.md`. Booting also needs the EFI loader (`GoyaDarwinBoot`) and a device tree: not built here yet.
