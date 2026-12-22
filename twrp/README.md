# TWRP avec support HFS+ / HFS pour la T110 et la T113

TWRP officiel ne lit ni HFS ni HFS+. Or le root filesystem iOS est en **HFS+**.
Sans ce support, la recovery ne peut ni vérifier la carte, ni sauvegarder le
root, ni le restaurer.

## 1. Le device tree existe déjà (vérifié)

`github.com/samsung-goya/twrp_device_samsung_goyawifi` — PXA988, Cortex-A9,
`TARGET_BOOTLOADER_BOARD_NAME := PXA986`. Son `recovery.fstab` donne la table
réelle de l'eMMC, ce qu'on cherchait depuis le début :

| partition | appareil | taille | contenu |
|---|---|---|---|
| EFS | `mmcblk0p4` | 20 Mio | EFS |
| PARAM | `mmcblk0p8` | 16 Mio | paramètres |
| RECOVERY | `mmcblk0p9` | 16 Mio | recovery |
| KERNEL | `mmcblk0p10` | 16 Mio | boot |
| CACHE | `mmcblk0p14` | 344 Mio | cache |
| SYSTEM | `mmcblk0p15` | **1485 Mio** | système Android |
| USER | `mmcblk0p16` | 5130 Mio | data |

C'est la réponse à « le n° et la taille de `system` » qui bloquait ce dépôt.

## 2. Ce qui manque pour HFS+

Le device tree dit :

```
TARGET_USERIMAGES_USE_EXT4 := true
TARGET_USERIMAGES_USE_F2FS := true
```

Ni HFS ni HFS+. Trois choses à ajouter, dans l'ordre :

1. **`recovery.fstab`** : une entrée pour la carte, lue en HFS+
   ```
   /ios_root   hfsplus   /dev/block/mmcblk1p2   flags=display="iOS root";backup=1
   ```
2. **le binaire `mount.hfsplus`** : TWRP monte via `fs_mgr`, qui lit
   `/etc/recovery.fstab` et appelle un helper. HFS+ n'a pas de helper dans AOSP ;
   il faut un `mount.hfsplus` compilé (la lib `hfsplus` de `libdmg-hfsplus`
   fournit les primitives de lecture, et Linux a `hfsplus.ko` — mais TWRP est
   en userland, donc c'est un helper FUSE ou un montage direct par le noyau).
3. **`TARGET_USERIMAGES_USE_HFSPLUS := true`** dans `BoardConfig.mk`, plus le
   noyau qui expose `hfsplus` (`CONFIG_HFSPLUS_FS=y` dans le `zImage` du device
   tree — à vérifier, c'est la voie la plus simple : le noyau monte, TWRP ne
   fait que lire).

## 3. Le noyau : vérifié, et il n'a PAS HFS+

Le `zImage` du device tree a été décompressé et lu (12 917 568 octets de noyau) :

```
Linux version 4.19.325-goyawifi-recovery+
hfsplus  0 occurrence
HFS+     0 occurrence
ext4   311 occurrences
f2fs    59 occurrences
vfat     3 occurrences
```

**Le noyau TWRP existant ne sait pas monter HFS+.** La voie « juste une ligne
dans `recovery.fstab` » est donc fermée : il faut un noyau recompilé avec
`CONFIG_HFSPLUS_FS=y` et `CONFIG_HFS_FS=y`.

## 4. Ce qu'il faut donc faire

| # | quoi | où |
|---|---|---|
| 1 | `CONFIG_HFSPLUS_FS=y`, `CONFIG_HFS_FS=y` | `kernel/` du device tree, `.config` + rebuild |
| 2 | entrée fstab `/ios_root hfsplus /dev/block/mmcblk1p2` | `recovery.fstab` |
| 3 | `TARGET_USERIMAGES_USE_HFSPLUS := true` | `BoardConfig.mk` |
| 4 | helper de montage si `fs_mgr` ne connaît pas `hfsplus` | `system/core/fs_mgr` |

Le point 4 est le vrai travail : AOSP n'a pas de `mount.hfsplus`. Deux chemins :
- **le plus propre** : le noyau expose `hfsplus`, et `fs_mgr` monte par
  `mount(2)` — il suffit d'ajouter le type à sa liste ;
- **le plus rapide** : un helper FUSE qui lit la carte et la présente à TWRP
  comme un dossier.

## 5. État

- device tree : trouvé, lu, tables de partitions récupérées ;
- noyau existant : **testé, HFS+ absent** ;
- noyau HFS+ : à recompiler ;
- compilation TWRP : arbre AOSP complet (≈ 50 Go), donc **en CI Linux**,
  jamais sur le PC Windows.
