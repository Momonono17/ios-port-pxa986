# Côté iOS 9 : ce qu'on peut faire, dans quel ordre

Le LCD côté XNU existe déjà dans `drivers/xnu/lcd/` (couche registres testable
+ points `HOOK()` pour XNU). Ce qui manque pour « faire le côté iOS 9 », c'est
la chaîne qui va du noyau au userland. Voilà les briques, dans l'ordre où elles
servent, et ce que chacune demande.

## 1. XNU 32 bits qui compile (le socle)

- Source : `apple-oss-distributions/xnu`, dernière branche qui garde
  `armv7` (autour de **xnu-3248.60.11**, la base d'iOS 9). Les versions plus
  récentes ont supprimé le support 32 bits.
- Ce qu'il faut fournir pour que ça compile : un `Makefile` de configuration
  `armv7` (pas de `arm64`), `-march=armv7-a`, et les en-têtes `pexpert/arm/`
  du platform expert — c'est exactement le rôle de `pe-pxa986/`.
- Rien de tout ça n'a encore été tenté ici : c'est le prochain gros morceau.

## 2. Le platform expert au format XNU

XNU n'appelle pas `main()` : il appelle une **structure `PE_state`** remplie
par `pexpert`, avec la liste des machines, les vecteurs d'interruption, les
timers et la mémoire libre. Concrètement :

    pexpert/arm/pexpert.h        struct PE_state, PE_Video, PE_boot_args
    pexpert/arm/pe_init.c        pe_init_kprintf(), pe_early_printf()
    osfmk/arm/start.s            le point d'entrée attendu par XNU

Notre `pe_main.c` fait déjà le travail (console, GIC, ICU, timers, sondes) :
il faut le **réécrire derrière ces interfaces-là**, pas le jeter.

## 3. Les drivers XNU

Chacun a déjà sa couche registres. Il reste à écrire la glue :

| Driver | État | Ce qui manque |
|--------|------|----------------|
| LCD/DSI | couche registres + test | `IOService` + `PE_Video` pour le framebuffer |
| Touch BT532 | couche registres | `IOHIDEventService` (ou input direct) |
| SDHCI/eMMC | couche registres | `IOBlockStorageDevice` |
| UART | couche registres | `IOSerialFamily` / console |
| GPIO, I2C | couche registres | services internes |

## 4. Le userland Darwin

- `apple-oss-distributions/Libc`, `dyld`, `libdispatch`, `CoreFoundation` :
  publics, compilables pour `armv7`.
- `launchd` : public aussi, mais il attend des interfaces Mach précises.
- **UIKit, SpringBoard, les frameworks iOS : pas publics.** Ce qui s'affiche
  sur l'écran d'un iPad (une icône, un dock) ne peut pas être recompilé depuis
  les sources. C'est le plafond du projet, et il est bas.

## 5. Le kernelcache d'iOS 9

Il était chiffré (Img3/KBAG) ; il est maintenant ouvert, voir
`notes/kernelcache-ouvert.md`. Sans les clés, impossible de réutiliser le userland tel
quel. Deux voies : recompiler depuis les sources ouvertes (partiel), ou
reconstruire un système minimal à nous (faisable, mais ce ne sera pas iOS).

## Par où commencer, vraiment

1. Faire compiler **xnu-3248 en armv7** avec un platform expert vide. Si ça
   compile et que le binaire est cohérent, on a un socle.
2. Écrire `pe_init.c` + `PE_state` pour PXA986.
3. Brancher le LCD en `PE_Video` : c'est la première chose **visible**.

Aucune de ces trois étapes n'a besoin du bootloader Samsung : elles se font en
local/CI. Le bootloader reste le blocage pour *exécuter* le résultat.
