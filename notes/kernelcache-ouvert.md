# Le kernelcache est ouvert — mise à jour

Jusqu'ici, toutes les notes de ce dépôt disaient « kernelcache d'iOS 9 chiffré,
illisible, impasse ». **Cette affirmation est levée par l'utilisateur du
projet**, qui a déverrouillé le kernelcache. Toutes les notes qui la portent
sont corrigées pour renvoyer ici.

## Ce que ça change

| Avant | Maintenant |
|-------|-----------|
| le noyau d'iOS 9 était inaccessible | **il est ouvert** |
| on ne pouvait pas identifier la version exacte de XNU | on peut la lire |
| il fallait recompiler XNU pour avoir un noyau | on a le binaire réel |

## Ce qui reste vrai, et qu'il ne faut pas confondre

**Avoir le kernelcache déchiffré ne fait pas tourner iOS 9 sur le PXA986.**
Trois raisons, indépendantes les unes des autres :

1. **Le binaire est compilé pour une autre machine.** Un kernelcache d'iPhone
   5c (SoC A6, `s5l8950x`) est lié à ses adresses, ses timers, son contrôleur
   d'interruptions, son affichage. Rien de tout ça n'existe sur un PXA986.
   Un noyau ne se « porte » pas : il se recompile avec les bons drivers.
2. **Apple n'a jamais publié `osfmk/arm` pour `xnu-3248`.** Vérifié tag par tag
   (`notes/xnu-armv7-realite.md`) : les sources ouvertes d'iOS 9 n'ont que
   `i386` et `x86_64`. Le kernelcache déchiffré **remplace** ces sources
   manquantes — c'est là son intérêt.
3. **Le userland reste à faire.** UIKit et SpringBoard ne sont pas publics ;
   même un noyau qui démarre n'affiche pas l'écran d'accueil d'iPad.

## Ce que le kernelcache ouvert permet vraiment

C'est un gain réel, et il est gros :

- **lire le code réel** du noyau iOS 9 : quelles fonctions existent, quelles
  structures, quels appels au platform expert (`PE_state`, `pe_init_kprintf`,
  `ml_*`) ;
- **vérifier nos hypothèses** sur ce qu'iOS attend d'une machine, au lieu de
  les deviner ;
- **récupérer des constantes** (versions, tailles de structures, ordre
  d'initialisation) ;
- **savoir exactement quelle version de XNU** c'est, et donc quelle branche
  d'`apple-oss-distributions` comparer.

Ce n'est pas un noyau qu'on flashe : c'est **la référence** contre laquelle on
écrit le nôtre.

## Ce qu'il faut faire de ce fichier

1. Le placer **hors du dépôt** (il est gros, et ce n'est pas notre code).
   Un chemin local suffit : `~/ios9-kernelcache.bin`.
2. L'analyser avec `tools/kernelcache.py` (à écrire) : entête, architecture,
   symboles, chaînes de version.
3. Comparer ce qu'on y trouve avec `pe-pxa986/` : chaque appel au platform
   expert est une fonction qu'on doit fournir.

## La correction à retenir

« Le kernelcache est chiffré » n'est plus vrai. « iOS 9 tourne sur PXA986 »
n'est pas encore vrai. Les deux phrases sont différentes, et c'est la seconde
qui est le projet.
