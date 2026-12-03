# L'userland iOS : ce qui est possible, et dans quel ordre

Cette note répond à « comment je fais l'userland iOS ». Elle est écrite pour ce
port précis (PXA986, pas de périphériques Apple) et pour ce qui existe
légalement : du code Apple public, pas des binaires extraits d'un iPhone.

## La réponse courte

On ne « porte » pas l'userland iOS d'un iPhone 5c : il est compilé pour les
périphériques Apple (DCP, IOKit Apple, SEP, IMG) et son code n'est pas publié.
Ce qui se fait réellement, en trois niveaux :

| Niveau | Ce qu'on obtient | Effort | Bloqué par |
|--------|------------------|--------|------------|
| 1. Darwin seul | un noyau XNU qui démarre et affiche une console | mois | drivers de base (fait à 30 %) |
| 2. Userland Darwin | un shell, des binaires, un système de fichiers | mois | SDHCI + MMU + port d'un libc |
| 3. Frameworks iOS | UIKit, SpringBoard… | années, et pas légalement distribuable | tout ce qui précède + du code Apple non public |

## Niveau 1 : XNU nu

Ce qu'il faut, dans l'ordre :

1. **Platform expert** — fait (branche `pe/mmio-cortexa9`), à valider sur la
   tablette.
2. **Console noyau** — driver série écrit (`drivers/xnu/uart`), à câbler.
3. **Stockage** — driver SDHCI/eMMC écrit (`drivers/xnu/mmc`), à câbler.
4. **MMU** — table de pages identité pour la RAM, mémoire device pour
   `0xd4xxxxxx`, caches. Rien n'est écrit encore ; c'est le prochain gros
   morceau côté noyau.
5. **Timers et IPC** — le PE a les timers ; il manque le calendrier noyau et
   `mach_absolute_time`.

À ce stade XNU démarre, imprime, et peut lancer un premier thread noyau.

## Niveau 2 : userland Darwin

- **libc** : Apple publie `Libc` (dépôt `apple-oss-distributions/Libc`) et
  `xnu`. Il faut le compiler pour ARMv7 avec la toolchain du projet (celle du
  CI), en remplaçant les appels spécifiques à Apple (mach, `os_unfair_lock`,
  `libplatform`) par leurs équivalents XNU — c'est le travail le plus ingrat.
- **Binaires** : `dyld` (public, `apple-oss-distributions/dyld`) et un shell.
  `bash`/`zsh` compilés statiquement pour ARMv7 suffisent pour commencer.
- **Système de fichiers** : HFS+ ou APFS ? APFS n'a pas de code public
  utilisable ; le plus simple est de monter une image ext2/ISO depuis le SDHCI
  et d'écrire un petit VFS, ou de rester sur un `ramdisk` au début.
- **Sans framebuffer**, tout cela se pilote par la série : c'est utilisable
  pour valider le noyau, pas pour une tablette.

## Niveau 3 : frameworks iOS

Il faut être clair : UIKit, SpringBoard, les services système d'iOS ne sont pas
publics, et les binaires d'un iPhone 5c sont liés aux périphériques Apple.
Le kernelcache est maintenant ouvert (`notes/kernelcache-ouvert.md`), mais même
déchiffrés ces binaires ne tournent pas sur
un PXA986 sans réécrire les couches Apple privées (DCP, IOKit Apple, SEP).

Ce qui est réaliste à terme :

- faire tourner des applications **écrites pour ce port** (une UI simple sur
  framebuffer + touch), pas des apps App Store ;
- réutiliser des composants **open source** d'Apple quand ils existent
  (Libc, dyld, CoreFoundation est public aussi) ;
- considérer UIKit comme hors périmètre tant que le noyau ne tourne pas.

## iOS ou iPadOS ? (la question de l'architecture)

Réponse courte : **ni l'un ni l'autre tel quel — et iPadOS est hors de
portée, pour une raison qui n'a rien à voir avec le port.**

- Le PXA986 est un **Cortex-A9, ARMv7, 32 bits**. Il n'exécute pas de code
  ARM64, point final.
- iOS 9 existe en 32 bits (iPhone 5c, iPad mini 1) : c'est la dernière version
  qui puisse, en théorie, tourner sur du 32 bits.
- iPadOS n'a **jamais** eu de version 32 bits : il démarre à iPadOS 13, sur des
  SoC ARM64 (A8 et suivants). Rien de ce qu'on écrit ici ne peut l'exécuter.
- Donc la cible réaliste, c'est **iOS 9 en 32 bits** — et encore, seulement la
  partie Darwin/XNU qu'on peut recompiler ; UIKit n'est pas public (voir plus
  bas).

Ce qui rend cette réponse vraie même si on changeait de tablette : le noyau
qu'on écrit est ARMv7 (`-mcpu=cortex-a9 -marm`). Le jour où le port viserait un
SoC ARM64, il faudrait un second noyau, pas une option de compilation.

## Est-ce que ce sera iOS, pas Android ?

Oui, par construction, et voilà sur quoi ça se voit :

| Android | Ce qu'on construit |
|---------|--------------------|
| noyau Linux, `init.rc`, `zygote`, `binder`, `surfaceflinger` | **XNU** : Mach (tâches, threads, IPC par ports), BSD (processus, VFS, sockets) |
| binaires Android (ARM, Bionic) | binaires **Darwin** (Libc d'Apple, dyld, launchd) |
| `boot.img` avec un kernel Linux + ramdisk Android | `boot.img` avec **le noyau qu'on écrit** (le format de conteneur est le même : c'est la seule chose empruntée à Android, parce que c'est ce que le bootloader de la tablette sait lire) |
| apps APK | rien au départ, puis des programmes compilés pour ce noyau |

Le `boot.img` n'est **pas** Android : c'est juste une enveloppe (un en-tête
de 1632 octets + le noyau + un ramdisk). Le noyau dedans est le nôtre, écrit
depuis `boot/start.S` ; à terme il sera XNU. Android ne sert que de
référence pour les adresses registres et de moyen de flash (TWRP).

## Ce que je peux faire maintenant, concrètement

Dans l'ordre où ça débloque le plus :

1. `drivers/xnu/lcd` + `dsi` : framebuffer, pour voir quelque chose.
2. `drivers/xnu/i2c` + `bt532` (touch) : pour interagir.
3. `drivers/xnu/gpio` : nécessaire au touch, au rétroéclairage, au card detect.
4. `drivers/xnu/gpu` (galcore/Vivante) : le plus dur, et le moins utile avant
   d'avoir un affichage 2D qui marche.
5. `kernel/mmuvm` : la table de pages, sans laquelle rien de tout ça ne peut
   être cacheable ni protégé.

L'ordre proposé est donc LCD → touch → GPIO → MMU → GPU, et pas GPU d'abord :
sans framebuffer, un GPU ne montre rien.

## Sources publiques utiles

- `apple-oss-distributions/xnu`, `Libc`, `dyld`, `CoreFoundation` : le code
  Apple réellement publié.
- `T110-android/android_kernel_samsung_goya` : les adresses et les séquences
  d'init des périphériques PXA986 (déjà utilisées dans `notes/`).
- Documentation ARM (DDI 0407) pour le Cortex-A9, et la spec SDHCI pour le
  stockage : les deux seules bases solides côté matériel.
