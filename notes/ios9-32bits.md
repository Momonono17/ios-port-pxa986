# Pourquoi iOS 9 en 32 bits, et ce que ça coûte

## La contrainte, une fois pour toutes

Le PXA986 est un **Cortex-A9 : ARMv7, 32 bits**. Pas d'ARM64, jamais. Donc :

- iOS 9 est **la dernière version qui existe en 32 bits** (iPhone 5c, iPad mini 1,
  iPad 2) : c'est la bonne cible, et c'est celle du dépôt ;
- iOS 16.5 / 17 / 27, comme Scion sur Galaxy S9, sont **hors de portée** : ils
  n'existent qu'en ARM64, avec des instructions que ce CPU ne connaît pas ;
- un port « privé » qui affiche un SpringBoard sur cette tablette est donc
  nécessairement **32 bits** lui aussi — donc dans la même famille qu'iOS 9.

## Ce qu'iOS 9 demande, et où nous en sommes

| Élément | iOS 9 (32 bits) | Notre dépôt |
|---------|-----------------|-------------|
| Noyau | XNU 3248 (armv7) | à venir : on écrit le platform expert |
| MMU | ARMv7, tables de pages, cache, domaines | **pas écrit** |
| Interruptions | GIC + ICU (contrôleur Marvell) | GIC/ICU écrits, jamais exécutés |
| Timers | A9 global timer + timer Marvell | écrits, jamais exécutés |
| Stockage | SDHCI / eMMC | écrit, jamais exécuté |
| Affichage | framebuffer + DSI + pont VX5B3D | écrit, jamais exécuté |
| Userland | dyld + Libc + launchd + frameworks | pas commencé |
| Kernelcache | binaire d'iOS 9 pour iPhone 5c | **ouvert** (`notes/kernelcache-ouvert.md`) |

## Le vrai mur, et il n'a pas bougé

Deux obstacles, et **aucun des deux n'est un driver** :

1. **Le bootloader Samsung ne lance pas notre noyau.** On a trois images (7 Ko,
   168 o, 132 o), toutes avec la bonne en-tête et la bonne adresse, et le logo
   revient à chaque fois. Tant que ça dure, tout le code est invisible.
2. **Le kernelcache d'iOS 9** était chiffré (Img3/KBAG) ; il est désormais
   ouvert, voir `notes/kernelcache-ouvert.md`. Il reste lié au matériel Apple : on ne
   peut pas reprendre le userland d'iOS 9 tel quel. Il faut recompiler les
   composants open source d'Apple (Libc, dyld, CoreFoundation) et écrire tout
   le reste — UIKit, SpringBoard n'existent pas en source.

## L'ordre qui a un sens

1. Faire exécuter **une instruction** par le bootloader (le smoke test, quand
   il sera pris).
2. Une fois la console série ou l'écran disponible : MMU, puis interruptions.
3. Alors seulement, porter XNU (compiler xnu-3248 en armv7) et lui donner nos
   drivers.
4. Le userland Darwin, très loin derrière.

Compter des mois, pas des jours : Scion, sur un SoC **documenté** avec des
arbres LineageOS complets, y a passé une équipe entière.
