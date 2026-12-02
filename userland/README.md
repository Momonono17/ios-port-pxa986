# Userland Darwin pour PXA986 (armv7)

Objectif : du code qui **s'exécute et s'affiche** sur la tablette, en armv7,
sans dépendre du kernelcache d'iOS 9 (chiffré, voir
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
