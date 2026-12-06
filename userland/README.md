# Userland Darwin pour PXA986 (armv7)

## La première userland Darwin (6 décembre 2026)

`tools/userland/mkinit.py` fabrique `/sbin/launchd` : un Mach-O armv7 statique
(ouvre `/dev/console`, écrit une ligne, boucle). `tools/userland/mkrootfs.sh`
le copie dans une image HFS de 2 Mio (`test/root.hfs`). Le noyau monte cette
image comme racine quand le chargeur la passe en ramdisk
(`/chosen/memory-map/RAMDisk`, arg de boot `rd=md0`), puis
`load_init_program()` exécute `/sbin/launchd`. Le workflow `build-xnu-hd2`
reconstruit l'image et les deux `test/boot-gdboot-*.img` à chaque noyau vert.

Elle ne fait qu'une chose : prouver que le noyau exécute du code utilisateur.
Pas de libc, pas de dyld, pas de shell — c'est la première marche du niveau 2
de `notes/userland-ios.md`.

Objectif : du code qui **s'exécute et s'affiche** sur la tablette, en armv7,
sans dépendre du kernelcache d'iOS 9 (ouvert, voir
`notes/xnu-armv7-realite.md`).

## Ordre

1. **`hello/`** — un binaire armv7 autonome qui écrit sur le framebuffer.
   Pas de libc, pas d'allocation : la preuve que la chaîne fonctionne.
2. **`libc/`** — Libc d'`apple-oss-distributions` compilée pour armv7, avec
   notre couche système à nous (syscalls à définir).
3. **`dyld/`** — le chargeur de Mach-O d'Apple, pour charger de vrais binaires
   compilés avec `clang -target armv7-apple-darwin`.

## Ce qu'il faut fournir pour que ça tienne

Un userland suppose un noyau qui lui donne :

| Service | Notre état |
|---------|------------|
| framebuffer | le test LCD l'a trouvé (`0x17000000`, 1024×600×4) |
| mémoire | pas de MMU, pas d'allocateur |
| interruptions / timer | GIC + ICU écrits, jamais exécutés |
| appels système | **rien** |
| chargement de binaires | rien |

Le point 1 (`hello/`) ne demande que le framebuffer : c'est pour ça qu'il
vient en premier.

## Réalité

UIKit, SpringBoard et les frameworks iOS **ne sont pas publics**. Le plafond de
cette voie est un système Darwin : du vrai code Apple, du vrai dyld, une vraie
Libc — mais pas l'écran d'accueil d'iPad.
