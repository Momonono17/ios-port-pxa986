# `fastboot getvar all` sur la tablette : ce qu'il dit

Sortie réelle (tablette, U-Boot) :

    version: 0.4
    version-bootloader: U-Boot 2027.01-rc2-g4a85c07c7bab
    downloadsize: 0x08000000
    max-download-size: 0x08000000
    serialno: 47900ab2423bd000
    version-baseband: N/A
    product: goyawifi
    platform: pxa986
    current-slot: a
    is-userspace: no

## Le fait décisif

**Aucune variable `partition-type:*` ni `partition-size:*`.** U-Boot n'expose
aucune partition à fastboot : il n'a pas le backend de stockage branché sur
l'eMMC. Donc `fastboot flash system` échouera — ce n'est pas une question de
commande, c'est une capacité absente.

`max-download-size = 0x08000000` = **128 Mio** : c'est la taille maximale d'une
image qu'on peut charger en RAM et démarrer. Notre userland fait 4 Kio, donc
aucune contrainte.

`current-slot: a` et `is-userspace: no` : U-Boot est configuré avec le support
A/B, mais `is-userspace: no` confirme qu'il tourne en mode bootloader, pas en
mode « userspace fastboot » (celui qui saurait écrire).

## Ce que ça donne concrètement

| Voie | Statut |
|------|--------|
| `fastboot flash system` | **non** — aucune partition exposée |
| `fastboot boot image.img` | **oui** — c'est ce qui marche déjà |
| TWRP + `dd` par adb | **oui**, à vérifier que TWRP répond |
| notre driver SDHCI | à écrire, mais c'est la bonne cible |

## Deux découvertes utiles

1. **`product: goyawifi`** — c'est le nom de code de la tablette
   (`ro.product.device` = `goya`), et la variante **Wi-Fi** (pas 3G). Ça
   confirme l'identité machine : c'est bien une SM-T110, pas une T111.
2. **`current-slot: a`** — U-Boot est configuré A/B. Ça veut dire qu'il *sait*
   parler de partitions, mais qu'aucune n'est déclarée pour fastboot. Un
   U-Boot recompilé avec `CONFIG_FASTBOOT_FLASH` + un backend `mmc` pourrait
   écrire. C'est la voie « propre » si on veut un jour flasher sans TWRP.

## Ce qui reste à faire pour écrire sur `system`

TWRP est le chemin le plus court aujourd'hui :

    adb push darwin-system.img /tmp/
    adb shell dd if=/tmp/darwin-system.img of=/dev/block/mmcblk0p<X>

Il faut le numéro de la partition `system`, donc la table
(`tools/dumptable.sh`). C'est la même information qui manque depuis le début,
et elle se lit sans rien risquer.
