# Goya iOS installer (TWRP zip)

Flash `goya-ios-installer.zip` from TWRP on the SM-T110. It writes the **SD card only**
(`mmcblk1`); the internal eMMC is never written. Verified so far only against a fake
disk file on a PC (`tests/installer_test.sh`), not on the tablet.

Card layout (same as jakaco/goya-ios-port `format-card.sh`, so both tools agree):

| p | start LBA | size | type | use |
|---|---|---|---|---|
| 1 | 8192 | 2 GiB | 0x0C FAT32 "DARWIN" | loader, kernel, device tree, ramdisk, `\goya\` |
| 2 | 4202496 | 2 GiB | 0xAF | iOS root filesystem |
| 3 | 16777216 | 64 MiB | 0xDA | boot overlay |

Minimum card: 8 GB.

- **Update** (card already has this layout): copies `p1/` to the card; if `/goya/root.hfs.gz`
  is on p1 it is checked (`gzip -t`) and written to p2.
- **Format**: only when an empty file `GOYA_ERASE_ME` is at the root of the card's first FAT
  partition. Rebuilds the MBR and the FAT32 (uses the ready-made `p1-empty.img.gz` that `build-zip.sh` puts in the zip (falls back to `mkfs.fat`)
  in the zip). Everything on the card is lost.

The iOS root filesystem is **not** in the zip: it comes from the user's own IPSW and key (Apple's
files are not redistributed). Build `root.hfs.gz` on a PC, copy it to `\goya\` on the card, flash.

`./build-zip.sh` builds the zip; files from `../build/p1/` are added to `p1/`.
