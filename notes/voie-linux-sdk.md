# Construire XNU 8019 depuis Linux, sans Mac

L'user a un Mac mais veut travailler sous Linux/Windows. Ce qui suit ne suppose donc
pas macOS : c'est le pont qu'il faut pour que le build Apple tourne sur Linux.

## Pourquoi le build casse, en une phrase

`SETUP/kextsymboltool/kextsymboltool.c:23:10: fatal error: 'libc.h' file not found`
— `libc.h`, `mach/mach.h`, `Availability.h` et le linker `ld64` viennent du **SDK
macOS**. Rien de tout ça n'est un réglage de makefile.

## Ce qui existe déjà pour ce problème exact

| projet | ce qu'il apporte | licence |
|---|---|---|
| `b-man/xnu-deps-linux` | en-têtes du SDK macOS (libc, mach, Availability…) et stubs pour les outils hôte | à vérifier fichier par fichier |
| `ld64` + `cctools-port` | un `ld64` qui produit du Mach-O sous Linux | APSL, ouvert |
| `darling` | une couche de compatibilité macOS complète | GPL-3, lourd |

`b-man/xnu-deps-linux` est exactement ce que `xnu-hd2` utilise : c'est pour ça que
Darwin 13 se compile chez nous aujourd'hui.

## La décision à prendre

| voie | coût | ce qu'on gagne |
|---|---|---|
| **A. Linux + `xnu-deps-linux`** | porter les en-têtes de 8019 (le SDK a bougé de Darwin 13 à 21) | le build tourne sur la machine de l'user, en CI Linux |
| **B. Mac une fois** | un `make` et c'est fini | le noyau du premier coup, mais pas de boucle de travail sous Linux |

Le vrai argument pour A : après le premier build, il faudra **des dizaines** de
reconstructions (une par correction de board). Autant les faire là où l'user
travaille.

## Vérifié dans le dépôt (API GitHub, pas de mémoire)

| ce qu'il faut | où c'est | présent |
|---|---|---|
| `libc.h` | `include/libc.h` | **oui** (HTTP 200) |
| `mach/`, `Availability.h`, `libkern/`, `mach-o/`, `servers/`, `sys/` | `include/` | oui |
| `ld64` qui produit du Mach-O | `cctools-836/ld64` | oui |
| `mig` | `cctools-836/` | oui |
| `kextsymboltool`, `setsegname` | `kext-tools/` | oui, avec leur `Makefile` |
| `libclang_rt.cc_kext.a` | `prebuilt/` | oui |

Le README donne la liste de paquets Ubuntu, donc le projet a été fait **pour
Linux** : `llvm`, `uuid-dev`, `libssl-dev`, `libblocksruntime-dev`,
`gcc-multilib`, `flex`, `bison`, `unifdef`, `tcsh`, les autotools.

**Réserve honnête** : ce dépôt n'a pas bougé depuis **2016**, et **n'a pas de
licence déclarée**. Il a été taillé pour Darwin 13. Les en-têtes qu'il porte sont
donc ceux d'il y a dix ans : `Availability.h` de Darwin 21, les nouveaux
`os/` headers et `osfmk/mach/` de 8019 n'y sont pas forcément. C'est le vrai
travail : comparer ce que 8019 demande à ce que ce dépôt fournit, et compléter.

## Ce que je vérifie avant d'écrire quoi que ce soit

1. quels en-têtes `xnu-deps-linux` fournit, et lesquels de 8019 manquent ;
2. si `cctools-port` fournit un `ld64` qui accepte `-arch armv7 -image_base` ;
3. si les outils hôte de 8019 (`kextsymboltool`, `setsegname`, `newvers`, `mig`)
   compilent contre ces en-têtes sans patch.

Ces trois réponses décident si A est une journée ou une semaine.
