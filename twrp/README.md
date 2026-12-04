# TWRP avec support HFS+ / HFS pour la T110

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

## 3. La voie la plus courte

Le noyau du device tree est un noyau Linux Android. S'il a `CONFIG_HFSPLUS_FS`,
alors **TWRP peut monter la carte sans une ligne de code** : il suffit de
l'entrée `recovery.fstab` et du `BoardConfig.mk`. C'est ce qu'il faut vérifier
en premier — `grep HFSPLUS` dans le `.config` du noyau.

## 4. État

- device tree : trouvé, lu, tables de partitions récupérées ;
- support HFS+ : **pas encore ajouté** ;
- compilation : nécessite l'arbre AOSP/TWRP complet (≈ 50 Go), donc **en CI
  Linux**, jamais sur le PC Windows.
