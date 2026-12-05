# Darwin 15+ pour armv7 : où en est le build (mesuré, pas supposé)

Le dépôt compilait du **Darwin 13** : `xnu-hd2`, dont `config/MasterVersion` vaut
`13.0.0`. La cible demandée est Darwin 15+, et cette note dit ce qui est vrai de
la seule source qui peut la donner : `apple-oss-distributions/xnu`, tag
**`xnu-8019.41.5`** (MasterVersion `21.1.0`, Darwin 21).

## Le code est là (vérifié dans l'arbre)

| ce qu'il faut | xnu-8019.41.5 |
|---|---|
| `osfmk/arm/` (32 bits) | **99 fichiers** : `arm_init.c`, `arm_vm_init.c`, `pmap`, `locore.s` |
| `pexpert/arm/` | **7 fichiers** : `pe_identify_machine.c`, `pe_init.c`, `pe_serial.c` |
| Cortex-A9 connu | `osfmk/arm/cpuid.h` : `CPU_PART_CORTEXA9 0xC09` → `CPUFAMILY_ARM_14` |
| cible `armv7` | `MakeInc.top` la liste (3 occurrences) |
| adresse de liaison armv7 | `-image_base 0x80001000` (`MakeInc.def`) |

C'est exactement ce que `xnu-3248` (iOS 9) n'avait pas. La Voie A de
`notes/xnu-armv7-realite.md` n'était donc pas une impasse : elle donne Darwin 21
en armv7, pas iOS 9.

## Où le build casse, mesuré run par run

Le workflow `apple-armv7-probe` essaie et rapporte. Cinq runs, cinq murs
successifs, chacun levé en donnant au build ce que le Mac fournit d'ordinaire :

| run | ce qui a arrêté | pourquoi |
|---|---|---|
| 1 | `wordlist: invalid second argument` | `MEMORY_SIZE := $(shell /usr/sbin/sysctl -n hw.memsize)` est vide |
| 2 | idem | même chose pour `SYSCTL_HW_PHYSICALCPU` |
| 3 | `env: '-o': No such file` | `HOST_FLEX := $(XCRUN) -find flex` est vide |
| 4 | `isysroot: No such file` | `HOST_CC := $(XCRUN) -find clang` est vide |
| 5 | `fatal error: 'libc.h' file not found` | **en-tête de la libc Apple** |

Les quatre premiers sont la même cause : le build est écrit pour un hôte macOS et
lit ses variables par `sysctl`/`xcrun`. Elles se passent sur la ligne `make`, donc
sans toucher l'arbre.

## Le vrai mur

```
SETUP/kextsymboltool/kextsymboltool.c:23:10: fatal error: 'libc.h' file not found
```

`libc.h` n'existe que dans le **SDK macOS**. Ce n'est pas un réglage : les outils
hôtes de XNU (`config`, `kextsymboltool`, `setsegname`, `mig`, `newvers`) sont
compilés contre la libc Apple, et leurs en-têtes (`libc.h`, `mach/mach.h`,
`cctools`), comme le linker `ld64` qui produit un Mach-O, viennent du SDK.

Avant ce point, **rien de spécifique à armv7 n'a encore été compilé** : le build
n'a pas dépassé la construction de ses outils.

## Ce que ça veut dire

| question | réponse mesurée |
|---|---|
| `osfmk/arm` de 8019 compile-t-il ? | **pas encore su** — le build n'y est pas arrivé |
| un runner Linux suffit-il ? | **non**, pas tel quel : il manque le SDK macOS |
| une machine macOS suffit-elle ? | oui pour le build ; il reste la board PXA988 à écrire |

Deux voies, et le choix n'est pas technique :

1. **Runner macOS** (`runs-on: macos-14` sur GitHub Actions, ou un Mac). Le build
   Apple passe tel quel, et le travail redevient ce qu'il doit être : une classe
   de board PXA988 + un device tree, comme `tools/xnu/pxa988/pe_pxa988.c` le fait
   déjà pour Darwin 13.
2. **Porter les outils hôtes** vers la libc de `b-man/xnu-deps-linux` (c'est ce que
   fait `xnu-hd2`). Possible, mais c'est refaire le travail que l'auteur de
   xnu-hd2 a déjà fait — pour une base Darwin 21 au lieu de Darwin 13.

La voie 1 est celle qui répond à la demande sans reconstruire un build system.

## Ce qui est en place

- `tools/xnu/apple-armv7-probe.sh` — clone le tag, imprime ce que l'arbre contient
  réellement, liste les outils hôtes présents/manquants, lance un `make` et
  rapporte où il s'arrête. Chaque valeur donnée au build est mesurée sur l'hôte.
- `.github/workflows/apple-armv7-probe.yml` — le lance, garde le log en artefact.
- Run de référence : **47573626733** (échec attendu, log complet).

## Le runner macOS : ce qui est vrai du dépôt

Deux essais, et une mesure plutôt qu'une supposition :

| run | ce qui s'est passé |
|---|---|
| 47574234148 (`macos-14`) | annulé **sans avoir lancé une seule étape** — annotation : `The configuration 'macos-14-arm64-us-default' is not supported` |
| 47574641148 (`macos-14`) | idem |
| 47574735250 (`macos-13`) | **en file d'attente** au moment où cette note est écrite |

Le dépôt est **public et appartient à un compte utilisateur**, deux conditions que
GitHub documente pour l'accès aux runners macOS. Le message d'annotation, lui,
parle de la configuration du runner, pas d'un refus de facturation — donc il faut
le lire comme « ce runner-là n'existe pas ici », et non comme « pas de macOS du
tout ». `macos-13` est la tentative qui le dira.

## Ce que le dépôt contient maintenant

- `tools/xnu/build-apple-macos.sh` — nomme chaque outil hôte dont le build a besoin
  (`xcrun`, `ld64`, `clang`, `mig`, `bison`, `flex`, `m4`), imprime le SDK et le
  `MasterVersion`, cherche la configuration machine `PXA988`, et **dit qu'elle est
  absente** en listant les boards arm que l'arbre propose. Il construit `DEFAULT`
  à la place : ce build répond à une question honnête — cet hôte sait-il produire
  de l'ARM — au lieu de prétendre avoir produit le noyau du PXA988.
- `.github/workflows/build-apple-macos.yml` — le lance sur `macos-13`, garde le log
  et tout `mach_kernel` produit en artefact.

## La configuration machine qui manque

C'est le travail suivant, et il est nommable :

| fichier | rôle |
|---|---|
| `osfmk/arm/board_config.h` | ce qu'une board fournit : timer, pic, uart, mémoire |
| `pexpert/arm/pe_identify_machine.c` | `device_type` → la classe de machine |
| device tree (`arm-io`) | ce que 8019 lit pour trouver le SoC |
| glue platform expert | `pe_init_platform`, les adresses du PXA986 |

`tools/xnu/pxa988/pe_pxa988.c` fait déjà ce travail pour Darwin 13 : c'est la
matière première, pas un point de départ à zéro.
