# make_hfs : créer un volume HFS+ sans macOS

TWRP ne sait pas **formater** en HFS+ (il a `mke2fs`, `mkfs.fat`, `mkexfatfs`,
mais pas `newfs_hfs`). Or la carte doit porter un volume HFS+ pour que le noyau
y monte le root iOS.

`make_hfs.c` écrit la structure d'un volume HFS+ vide : en-tête de volume
(signature `H+`, version 4), nœuds d'en-tête des B-trees catalogue et extents,
bitmap d'allocation, et les cinq forks avec leurs extents. C'est du TN1150.

## Pourquoi c'est compilé pour l'hôte, pas pour la tablette

`make_hfs` s'exécute **au moment de préparer la carte**, pas sur la tablette.
Il n'a donc pas besoin d'un `open`/`write` ARM : il tourne sur la machine qui
construit le zip, ou en CI.

La tentative de le lier en statique pour ARM a échoué, et c'est normal :
`arm-none-eabi` n'a pas de libc système (`_open`, `_write`, `_close`, `_lseek`
n'existent pas dans newlib-nano). Il faudrait écrire des appels système bruts.
C'est inutile ici.

## Utilisation

```
make host        # construit make_hfs pour la machine courante
make check       # écrit un volume de 8 Mio et le relit octet par octet
./make_hfs_host image.hfs 2048
```

## Ce qui est vérifié par le test

| offset | valeur attendue |
|---|---|
| 1024 | `0x482B` (signature `H+`) |
| 1026 | `0x0004` (version) |
| 1064 | `0x00001000` (bloc d'allocation 4 Kio) |
| 1068 | `0x00000800` (2048 blocs pour 8 Mio) |
| 1152 | `0x00000001` (extent du catalogue) |
| bloc 3 | `0xF0` (blocs 0–3 utilisés) |
