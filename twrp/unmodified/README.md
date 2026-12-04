# TWRP 3.6.2_9-0 goya : ce que l'image contient vraiment

Image analysée : `twrp-3.6.2_9-0-goya.img.tar` → `recovery.img`, 11 386 880 octets.
Lue, décompressée, et son ramdisk extrait (3 098 entrées).

## Le header

| champ | valeur |
|---|---|
| kernel | 3 802 408 o à `0x10008000` |
| ramdisk | 7 580 267 o à `0x11000000` |
| tags | `0x10000100` |
| page | 2048 |
| name | *vide* (une recovery peut donc avoir un nom vide) |
| cmdline | `androidboot.selinux=permissive androidboot.hardware=pxa988` |

## Le noyau

```
Linux version 3.4.5-teamwin+ (gcc 4.6.x-google) #1 SMP PREEMPT
hfsplus  0 occurrence
hfs      0 occurrence
ext4   343 occurrences
f2fs     0 occurrence
```

**Pas de HFS+, pas de HFS.** Et **pas de f2fs** non plus — alors que le
`recovery.fstab` de l'image déclare `/data` en **ext4**, pas en f2fs.

## La table de partitions, lue dans l'image

```
/mrd       mmcblk0p1     /efs      mmcblk0p4   /recovery  mmcblk0p9
/boot      mmcblk0p10    /radio    mmcblk0p11  /custom    mmcblk0p12
/preload   mmcblk0p13    /cache    mmcblk0p14  /system    mmcblk0p15
/data      mmcblk0p16    /external_sd  mmcblk1p1 (vfat)
```

`/system` = **`mmcblk0p15`**. C'est la réponse définitive, lue dans l'image que
tu vas flasher — pas dans un fichier de device tree.

## Ce que ça change pour HFS+

Le `recovery.fstab` de cette image ne peut pas recevoir une ligne
`/ios_root hfsplus ...` telle quelle : `recovery` (le binaire) charge les types
de système de fichiers **compilés dans le noyau**, et ce noyau n'a pas `hfsplus`.
Ajouter la ligne donnerait « Unable to mount /ios_root », pas un montage.

Trois voies, de la plus propre à la plus rapide :

1. **recompiler le noyau 3.4.5 avec `CONFIG_HFSPLUS_FS=y`** et le remettre dans
   cette image (le reste du ramdisk est intact) — c'est la voie normale ;
2. **helper FUSE** : compiler `hfsplus-fuse` pour armv7 et le poser dans
   `sbin/`, avec un script qui monte la carte sur `/ios_root` au démarrage de
   TWRP — ne touche pas au noyau ;
3. **monter par l'hôte** : copier le root depuis un PC, pas depuis la tablette.

## Le dossier `test`

Toutes les images de test (`*.img`, `boot.img`, `recovery.img`, zip de test) vont
dans **`test/`**, jamais à la racine ni dans `tools/`. Le jour où l'userland iOS
démarre, le noyau s'appellera **`stable xnu kernel`**.
