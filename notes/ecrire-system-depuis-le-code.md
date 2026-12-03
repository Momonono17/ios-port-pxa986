# Écrire sur `system` : qui peut le faire

Tu as raison sur un point, et c'est important de le formuler exactement.

## U-Boot fait deux choses différentes

| Commande | Ce qu'elle fait | Écrit sur l'eMMC ? |
|----------|-----------------|--------------------|
| `fastboot boot image.img` | charge l'image en **RAM** et saute dessus | **non** |
| `fastboot flash system sys.img` | écrit l'image **sur la partition** | **oui**, si U-Boot a un backend de stockage |

`fastboot flash` n'est pas magique : U-Boot doit avoir le pilote eMMC et le
protocole `fastboot` avec écriture. Sur cette tablette, `fastboot boot`
fonctionne — donc U-Boot a le protocole. La question est de savoir s'il expose
`system` en écriture.

**Le test ne coûte rien et ne casse rien** :

    fastboot devices
    fastboot getvar all          # liste les partitions et les tailles
    fastboot flash system /dev/null   # refusé, mais dit si la partition existe

Si `getvar all` ne liste pas `system`, U-Boot n'a pas le backend d'écriture :
il ne fait que du boot en RAM.

## Les trois voies pour écrire sur `system`

### A. U-Boot avec écriture (si `getvar all` liste `system`)
Le plus simple : `fastboot flash system sys.img`. Rien à écrire.

### B. TWRP (recovery)
TWRP sait écrire sur l'eMMC — c'est son métier. `adb push sys.img /tmp/` puis
`adb shell dd if=/tmp/sys.img of=/dev/block/mmcblk0p<X>`. Pas de terminal
nécessaire, tout passe par adb.

### C. Notre propre code (le plus intéressant)
Notre `probe` tourne déjà sur la tablette. Lui ajouter un **driver SDHCI**
(`drivers/xnu/mmc/pxa986_sdhci.c` existe déjà, jamais exécuté) lui permet
d'écrire sur l'eMMC depuis notre code, sans TWRP, sans U-Boot.

C'est la voie qui a de la valeur à long terme : **le jour où il n'y a plus
Android ni TWRP, c'est notre code qui doit savoir écrire sur son disque.**

## Ce que ça change dans l'ordre du projet

1. `fastboot getvar all` → savoir si U-Boot écrit (2 minutes, zéro risque).
2. Si non : TWRP + `dd` (aujourd'hui).
3. En parallèle : le driver SDHCI, pour ne plus dépendre de personne.

Le point 3 est celui qui compte pour la suite : le système Darwin devra lire
son propre disque de toute façon. Autant que ce soit la même brique.
