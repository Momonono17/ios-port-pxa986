# GoyaDarwinBoot

Le petit chargeur qui fait le pont entre un bootloader qui attend un noyau Linux
et notre noyau XNU, qui est un **Mach-O armv7**.

## Pourquoi il existe

U-Boot (`fastboot boot`) et S-Boot Samsung (`fastboot flash boot`) font tous les
deux la même chose : copier le payload du `boot.img` à l'adresse écrite dans
l'en-tête, puis sauter au **premier octet** de ce payload. Pour un noyau Linux,
ces octets sont du code ARM. Pour notre noyau, ce sont les quatre octets
`ce fa ed fe` — la signature Mach-O — et le processeur exécute n'importe quoi.

GoyaDarwinBoot est placé devant. Il est assemblé pour être lié à l'adresse que
l'en-tête déclare, donc le saut du bootloader tombe sur son point d'entrée ; il
vérifie le noyau, lit son point d'entrée, l'annonce sur le port série et à
l'écran, puis saute dedans.

## Disposition du fichier

| offset | contenu |
|---|---|
| `0x000` | `b gdboot_entry` (4 octets) |
| `0x004` | `"GDBOOT\0\0"` (8 octets) — identité, visible dans un hex dump |
| `0x00C` | offset du payload dans le fichier (écrit par `tools/goyadarwinboot.py`) |
| `0x010` | offset de `gdboot_entry` depuis `_start` |
| `0x014` | code, puis `0x38A` = début du Mach-O |

La position du mot à `0x00C` fait partie du format, pas du bon vouloir de
l'assembleur : 4 octets de branchement, 8 d'identité. Le loader, le builder et le
workflow lisent tous les trois ce même octet.

## Ce qu'il fait, dans l'ordre

1. sauve `r1` (machine id) et `r2` (ATAGs) — sans en dépendre ;
2. prend sa propre pile de 4 Kio, dans `.bss` ;
3. lit l'offset du payload et vérifie qu'il reste dans le fichier ;
4. vérifie la signature Mach-O (`0xfeedface`, pas `0xcefaedfe`), le type CPU
   ARM (12) et `MH_EXECUTE` (2) ;
5. parcourt les *load commands* jusqu'à `LC_UNIXTHREAD` (5), vérifie le *flavour*
   `ARM_THREAD_STATE` (1) et `count >= 17`, puis lit le PC dans l'état du thread ;
6. écrit sa progression sur **UART1** (`0xD4017000`, 115200 8N1) et des pavés
   magenta sur le framebuffer (`0x17000000`) ;
7. saute au PC du noyau.

En cas d'échec il **s'arrête** (`wfi`) avec un message précis au lieu de
redémarrer : un bootloader muet transforme un fichier invalide en « matériel
cassé ».

## Deuxième moitié : `gdload.c` (ajoutée le 2026-12-05)

Avant, le chargeur sautait directement au PC du Mach-O. Ce PC est une adresse
**virtuelle** (`0x800cd8e0`) et la MMU est coupée : le saut tombait dans le vide
et la tablette redémarrait aussitôt. `gdload.c` fait maintenant ce que
`GoyaDarwinBoot.efi` de jakaco fait :

- copie chaque segment à `0x17300000 + (vmaddr - 0x80000000)`, met la zone à zéro
  (BSS et première table L1 à `topOfKernelData`) ;
- construit `boot_args` (virtBase, physBase, memSize, topOfKernelData, vidéo
  `0x17000000` 1024x600x32, ligne de commande `-v debug=0x14e rd=md0 cpus=1`) ;
- vide les caches, coupe la MMU, saute à l'entrée **physique** avec `r0 = boot_args`.

À l'écran, de gros carrés en haut à gauche (ligne 40-56), un par étape : 1 = le code C
tourne, 2 = Mach-O compris, 3 = disposition calculée, 4 = un mot écrit à la destination,
5 = relu, 6 = mémoire effacée, 7 = segments copiés, 8 (bleu) = on entre dans le noyau.
Sous eux, de petits carrés : jaunes = 1 Mio effacé, cyan = 1 Mio copié. Un carré
**rouge** = refus (Mach-O invalide, adresses hors zone, relecture différente).

La pile est à `0x2F000000` (DRAM libre sous l'image) : en `.bss` elle recouvrait le
noyau ajouté à la suite du blob.

Pas encore : arbre de périphériques (`deviceTreeP = 0`), ramdisk.

## Ce qu'il ne fait pas (encore)

- pas de MMU, pas de caches, pas d'arbre de périphériques ;
- pas de `arm_init.c` : la machine n'est pas dans l'état qu'un vrai noyau XNU
  attend à son entrée.

C'est le contrat suivant. Le simuler produirait un noyau qui meurt vingt
instructions plus loin sans laisser de trace.

## Construire

```bash
# nécessite un assembleur ARM (gcc-arm-none-eabi)
cd goyadarwinboot && make LOAD_ADDR=0x30000800

# ou l'image complète, noyau inclus, depuis la racine
python tools/goyadarwinboot.py \
  --kernel out/mach_kernel.release.pxa988 \
  --out test/boot-gdboot-uboot.img --load-addr 0x30000800
```

Deux adresses, deux images :

| fichier | adresse | bootloader |
|---|---|---|
| `test/boot-gdboot-uboot.img` | `0x30000800` | U-Boot, `fastboot boot` |
| `test/boot-gdboot-sboot.img` | `0x10008000` | S-Boot, `fastboot flash boot` |

Le workflow `.github/workflows/goyadarwinboot.yml` construit les deux et **relit
les images finies** : identité à `0x4`, mot d'offset à `0x00C`, puis le Mach-O
juste après. Un échec du workflow est une erreur de fichier, pas une erreur de
tablette.

## Erreurs déjà rencontrées

Chacune a été vue en relisant le fichier produit, jamais en regardant le code :

- `0x00FF00FF` n'a pas d'encodage immédiat ARM → construit avec `mvn` + `bic` ;
- `-Wl,…` est la syntaxe du driver gcc, pas de `ld` → `--defsym=…` ;
- `all: .PHONY` faisait échouer `make` juste après avoir écrit l'ELF ;
- `.bss` en `NOLOAD` ne suffisait pas : le compteur de position avançait quand
  même, `__gdboot_end` tombait à 5040 dans un blob de 930 octets → calcul depuis
  `ADDR(.data) + SIZEOF(.data)` ;
- `--gc-sections` supprimait `.text.entry` (seul l'en-tête ELF y fait
  référence, et ce n'est pas une relocalisation) → `KEEP` ;
- le linker découpe les sections d'entrée non nommées → toute la tête du fichier
  est dans `.text.entry`, que le script place en premier ;
- le mot d'offset était calculé à l'exécution, donc invisible dans le fichier →
  il est écrit par le builder, qui le relit.

### Racine sur la carte SD (au lieu du ramdisk)
Par défaut la ligne de commande est `rd=md0` (ramdisk). Pour démarrer l'iOS 9 de la carte SD (p2, HFS+) :
`GD_ROOT=disk0s2 python tools/goyadarwinboot.py --kernel … --out … --load-addr 0x30000800`.
Le noyau ne lit que les tables MBR : l'installeur (`tools/twrp/mk-ios6-sd.sh`) convertit la table GPT en MBR.
