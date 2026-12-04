# make_hfs : créer un volume HFS+ sans macOS

TWRP ne sait pas **formater** en HFS+ (il a `mke2fs`, `mkfs.fat`, `mkexfatfs`,
mais pas `newfs_hfs`). Or la carte doit porter un volume HFS+ pour que le noyau
y monte le root iOS.

`make_hfs.c` écrit la structure minimale d'un volume HFS+ (HFS Plus Volume
Header v4, MDB, catalog, extents, allocation bitmap, volume bitmap) : un volume
vide, valide, que `hfsplus` (libdmg-hfsplus) et le noyau Linux `hfsplus.ko`
savent ouvrir.

Ce n'est pas un formateur complet : pas de fichiers, pas de répertoires, juste
un volume propre que le noyau monte et dans lequel le rootfs est ensuite copié.

## Utilisation

```
make_hfs <image> <taille_Mo>
```

Écrit `image` de `taille_Mo` Mo, formatée en HFS+ vide.

## Ce qui est écrit

| zone | contenu |
|---|---|
| 0x000–0x3FF | boot blocks (zéros) |
| 0x400 | `HFS Plus Volume Header` (signature `H+`, version 4) |
| 0x800 | catalog B-tree (une feuille vide, un nœud racine) |
| après | extents B-tree, bitmap d'allocation |
