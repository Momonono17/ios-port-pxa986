# Ce qui a déjà été fait ailleurs (et ce que ça change pour nous)

Réponse courte à « quelqu'un a fait booter iOS 7 ? » : **iOS 7 sur du matériel
non-Apple, non, personne.** Mais des gens ont fait beaucoup plus proche de nous
que je ne le pensais, et ça change deux choses.

## Ce qui existe vraiment (novembre 2026)

| Projet | Ce qu'il fait | Source |
|--------|---------------|--------|
| **Scion** | fait tourner **XNU** (le noyau d'iOS) **en direct** sur Galaxy S9 (Exynos 9810), sans Android dessous. iOS 16.5 et 27 atteignent l'écran d'accueil, avec écran, tactile, stockage, Wi-Fi, audio, capteurs. GPU via Mesa Panfrost. | scion-project.github.io |
| HakiOS | le port XNU-sur-Android dont Scion est un fork | (cité par Scion) |
| ios-sweet, ios-a5xelte, wardevsa | couches SoC sous HakiOS (Snapdragon, Exynos 7420) | (cité par Scion) |
| UniXNU | XNU sur matériel ARM64 non-Apple, via UEFI | unixnu.com |
| openiBoot / iDroid | le chemin inverse : Linux/Android sur iPhone | iDroid-Project |

Tous ces projets sautent par-dessus **iBoot** : ils écrivent leur propre
chargeur, ou utilisent celui d'Android (TWRP), et démarrent XNU directement.

## Ce que ça nous dit pour le PXA986

1. **Le chemin est connu et il marche.** « XNU sur un SoC qui n'est pas
   d'Apple, avec des drivers écrits à la main » n'est plus une hypothèse : c'est
   un projet avec des dizaines de drivers et deux versions d'iOS.
2. **Mais tous les ports réels visent au minimum un Cortex-A53/A57 en ARM64.**
   Le PXA986 est un **Cortex-A9 ARMv7 32 bits** : aucun de ces projets ne
   tourne dessus, et aucun n'a de branche 32 bits. XNU 8796 (iOS 16.5)
   n'existe qu'en ARM64.
3. **La cible réaliste pour nous reste XNU 32 bits** — les dernières sources
   XNU qui compilent en ARMv7 sont autour de xnu-2782 / iOS 9 / iOS 10. C'est
   exactement ce que le dépôt vise, et c'est cohérent.
4. **Ce qui manque dans tous les cas, c'est le même travail que le nôtre** :
   MMU, interruptions, timers, stockage, affichage. C'est ce qu'on écrit.

## La leçon pratique

Scion a passé des mois sur des SoCs **documentés** et avec des arbres LineageOS
complets. Sur le PXA986, on a les adresses registres du noyau T110 mais **rien
n'a encore tourné** : la prochaine étape n'est pas un driver de plus, c'est de
faire exécuter une seule instruction par le bootloader. Tant que le logo
Samsung revient, tout le reste est de l'écriture à l'aveugle.
