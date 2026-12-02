# Port iOS 9 -> Marvell PXA986 (squelette)

Etat : squelette uniquement. Rien ne compile et rien ne demarre a ce stade.

## Dossiers
- xnu-src/      : source XNU generique (a telecharger, version a determiner depuis le kernelcache chiffre)
- pe-pxa986/    : platform expert a ecrire (interruptions, timers, UART, MMU de base)
- drivers/      : pilotes a ecrire (ecran, tactile, stockage, WiFi, audio, alimentation)
- notes/        : registres et documentation du SoC

## Blocages connus
1. Le kernelcache du 5c est chiffre (Img3 avec KBAG). Il faut les cles pour le lire.
2. Le DCP n'existe pas sur le 5c : pas de firmware d'affichage a reutiliser.
3. Le PXA986 n'a aucun peripherique Apple : tout le platform expert est a ecrire.

## Etape suivante
Identifier la version XNU exacte, puis telecharger la source generique correspondante.
