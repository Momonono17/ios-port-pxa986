# Goya iOS installer (TWRP zip)

Flash `goya-ios-installer.zip` from TWRP on the SM-T110 (goyawifi, Marvell) or the SM-T113 (goyave, Spreadtrum): same SD layout on both, `mmcblk1`; run it from the goyave TWRP 3.7.0 on the T113. It writes the **SD card only**
(`mmcblk1`); the internal eMMC is never written. Verified so far only against a fake
disk file on a PC (`tests/installer_test.sh`), not on the tablet.

Card layout (same as jakaco/goya-ios-port `format-card.sh`, so both tools agree):

| p | start LBA | size | type | use |
|---|---|---|---|---|
| 1 | 8192 | 2 GiB | 0x0C FAT32 "DARWIN" | loader, kernel, device tree, ramdisk, `\goya\` |
| 2 | 4202496 | 5 GiB | 0xAF | iOS root filesystem |
| 3 | 14688256 | 64 MiB | 0xDA | boot overlay |

Minimum card: **7.07 GiB (an 8 GB card, 15 663 104 sectors, fits)** — the size of the three
partitions, nothing more.

The overlay used to sit at the 8 GiB mark, so the installer demanded a card of
16 777 216 sectors. No card sold as "8 GB" has that: 8 GB is 8 000 000 000 bytes
(15 663 104 sectors, 7.29 GiB), and a card that really holds 8 GB is the same.
A 7.36 GiB card was refused with "need 8 GB or more" while having room to spare.
p3 now starts right after p2; p1 and p2 keep their fixed sizes (p2 is 5 GiB so apps and /var have room) because
`p1-empty.img.gz` and `root.hfs` were made for exactly those.

The size check reports what it measured: `card too small: 4096 MiB, need 7236 MiB`.

- **Update** (card already has this layout): copies `p1/` to the card; if `/goya/root.hfs.gz`
  is on p1 it is checked (`gzip -t`) and written to p2.
- **Format**: only when an empty file `GOYA_ERASE_ME` is at the root of the card's first FAT
  partition. Rebuilds the MBR and the FAT32 (uses the ready-made `p1-empty.img.gz` that `build-zip.sh` puts in the zip (falls back to `mkfs.fat`)
  in the zip). Everything on the card is lost.

The iOS root filesystem is **not** in the zip: it comes from the user's own IPSW and key (Apple's
files are not redistributed). Build `root.hfs.gz` on a PC, copy it to `\goya\` on the card, flash.

`./build-zip.sh` builds the zip; files from `../build/p1/` are added to `p1/`.

## From the postmarketOS recovery (busybox, no TWRP)

`sh install.sh goya-ios-installer.zip [reboot]` runs the same installer in any busybox shell. It needs `unzip`,
`gzip`, `dd`, `cmp` and `od`. Without `getprop` the device is checked through `/proc/device-tree/model`.
Copy the zip to the tablet's internal storage when the card is to be erased (the card is vfat, so a zip can
also sit on it for a plain update).
