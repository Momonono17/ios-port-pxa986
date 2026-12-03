# XNU en armv7 : ce qui est possible, et ce qui ne l'est pas

Vérifié en lisant l'arbre Apple (`apple-oss-distributions/xnu`) sur GitHub, pas
de mémoire. C'est important, parce que le projet en dépend entièrement.

## Le fait qui change tout

| Tag | `osfmk/arm` | `pexpert/arm` |
|-----|-------------|---------------|
| `xnu-2782.40.9` (iOS 8) | **absent** | **absent** |
| `xnu-3248.60.10` (iOS 9) | **absent** | **absent** |
| `xnu-4570.71.2` (iOS 10) | **présent** | présent |
| `xnu-4903.221.2` (iOS 12) | présent | présent |

**Les sources ouvertes d'Apple ne contiennent le support 32 bits ARM qu'à
partir de `xnu-4570`.** Les branches d'iOS 9 (`xnu-3248`) et d'iOS 8
(`xnu-2782`) n'ont ni `osfmk/arm` ni `pexpert/arm` : uniquement `i386` et
`x86_64`. Ce ne sont pas des branches « incomplètes » — Apple n'a jamais publié
le port ARM 32 bits de cette époque.

Conséquence directe : **« booter iOS 9 » en recompilant XNU n'est pas
possible.** Pas difficile : impossible. Le noyau d'iOS 9 pour iPhone 5c existe
seulement sous forme de kernelcache — désormais **ouvert**, voir
`notes/kernelcache-ouvert.md`.

## Ce qui est possible

### Voie A — XNU 4903 (iOS 12) en armv7

- `osfmk/arm` **et** `pexpert/arm` existent, avec `board_config.h`,
  `pe_identify_machine.c`, `pe_serial.c`, `pe_init.c`.
- `pe_identify_machine.c` ne connaît que quatre SoC : `s3c2410-io`,
  `integratorcp-io`, `olocreek-io`, `omap3430sdp-io`, `s5i3000-io`,
  `bcm2837-io`. **Aucun Marvell.** Il faut en ajouter un.
- `pe_serial.c` a un UART Samsung S3C et un PL011. Le PXA986 a un **UART
  Marvell** : à écrire.
- Le build se fait avec `make` + `bsdmake` sur macOS, pas en CI Linux : c'est
  un vrai obstacle pour nous.

C'est la voie la plus proche de « faire tourner XNU ». Elle donne un noyau
Darwin 32 bits, pas iOS 9.

### Voie B — un userland sans XNU

Beaucoup plus simple et entièrement faisable en CI Linux : compiler
**dyld + Libc** d'`apple-oss-distributions` pour armv7, et les faire tourner sur
notre platform expert à nous. On n'obtient pas iOS, on obtient du Darwin — mais
on obtient quelque chose qui **s'exécute et s'affiche**, ce qui est le seul
critère qui compte à ce stade.

### Voie C — le kernelcache d'iOS 9

Le kernelcache est maintenant ouvert (voir `notes/kernelcache-ouvert.md`).
Avant, il fallait les clés de déchiffrement (KBAG) ; elles ne sont pas publiques et
ne se devinent pas. Impasse, sauf dump mémoire depuis un iPhone 5c jailbreaké
avec le SecureROM exploité — hors de portée ici.

## Ce que je propose

1. **Voie B d'abord** : un userland Darwin minimal en armv7 qui s'affiche à
   l'écran, chargé par notre code. Ça se fait en CI, ça ne dépend d'aucune clé,
   et ça prouve la chaîne complète noyau → userland.
2. **Voie A ensuite**, si le build XNU devient possible (machine macOS ou
   image Docker avec `bsdmake`).
3. iOS 9 exact : le kernelcache ouvert est la **référence**, pas un binaire à
   flasher (`notes/kernelcache-ouvert.md`).

## Mise à jour du dépôt

`pe-pxa986/fb-test/` (le test LCD) est retiré : le LCD est acquis, il ne sert
plus de test. Son code reste dans l'historique git (`git log -- pe-pxa986/fb-test`).
