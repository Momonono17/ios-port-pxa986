# La board PXA988 pour XNU 8019 (Darwin 21)

Le build Linux s'arrête au SDK macOS (`notes/darwin-15-build.md`). Ce qui suit est
tout ce qui manquait **côté code**, et qui ne dépend pas de l'hôte.

## Les cinq choses qu'une board est

Lues dans l'arbre `xnu-8019.41.5`, pas supposées :

| # | fichier | ce qui s'y joue |
|---|---|---|
| 1 | `makedefs/MakeInc.def` | `SUPPORTED_ARM_MACHINE_CONFIGS` vaut `NONE` : **aucune** board arm 32 bits n'est acceptée |
| 2 | `makedefs/MakeInc.def` | `MACHINE_FLAGS_ARM_<nom>` : `CFLAGS` **et** `SFLAGS` lisent `$($(addsuffix $(CURRENT_MACHINE_CONFIG),MACHINE_FLAGS_$(CURRENT_ARCH_CONFIG)_))` — c'est le seul chemin pour un `-D` |
| 3 | `makedefs/MakeInc.def` | `ARCH_FLAGS_ARM = -arch $(ARCH_STRING_FOR_CURRENT_MACHINE_CONFIG)` |
| 4 | `pexpert/pexpert/arm/board_config.h` | **fichier vide en amont** (un garde et rien d'autre) : c'est là qu'une board se déclare |
| 5 | `pexpert/arm/pe_identify_machine.c` | la branche `__arm__` finit par `return 0` si aucune classe de board n'est définie |

Le point 5 est le piège : sans classe, `pe_arm_init_timer()` retourne 0, les
interruptions ne démarrent jamais, et le noyau meurt **avant** de pouvoir paniquer.

## Ce qui est écrit

- **`xnu/pxa988/board/board_config.h`** — `BOARD_CONFIG_PXA988` et
  `ARM_BOARD_CLASS_PXA988`. Classe générique et non T8002 : le PXA988 n'a pas
  d'AIC Apple, son contrôleur est le **GIC du Cortex-A9**, donc le gestionnaire FIQ
  est `fleh_fiq_generic` (celui de `osfmk/arm/locore.s`) et seul le décrémenteur
  est propre à la board.
- **`xnu/pxa988/board/pxa988_timebase.h` / `.c`** — `pxa988_get_decrementer` /
  `pxa988_set_decrementer` sur le timer privé du MPcore (`0xF8F00600`). Le timer
  compte **à rebours**, le noyau veut un compteur croissant : la lecture est
  `0 - count`, et l'écriture recharge `0 - value`. L'accès registre passe par un
  pointeur `volatile` et non par `ml_io_map` : ça tourne avant que la VM ait de
  quoi mapper, et l'adresse du MPcore est fixe.
- **`xnu/pxa988/board/pxa988.dts`** — l'arbre de périphériques. `8019` ne connaît
  aucune board en dur : `pe_identify_machine.c` lit `/arm-io` (`device_type` →
  `gPESoCDeviceType`, `ranges[1]` → base du SoC), `/cpus` (`state`,
  `timebase-frequency`, …), puis trouve le GIC et le timer **par propriété**
  (`SecureDTFindEntry("interrupt-controller","master")`,
  `SecureDTFindEntry("device_type","timer")`) et **ajoute leur `reg` à la base du
  SoC** — d'où les offsets `0x101000` et `0xF0600`.
- **`xnu/pxa988/apply-to-xnu-apple.sh`** — fait les cinq éditions, imprime chacune,
  puis relit ce qu'il a écrit.
- **`tools/xnu/build-apple-macos.sh`** — appelle ce script avant de construire.

## Vérifié en le lançant

Sur une copie de l'arbre réel : 5 mentions dans `MakeInc.def`, 8 dans
`board_config.h`, 10 dans `pe_identify_machine.c`, et la chaîne `else` /
`#if defined(ARM_BOARD_CLASS_PXA988)` / `} else` / `#if defined(__arm64__)` relue
ligne à ligne — c'est la même forme que le cas T8002, avec nos adresses.

## Ce qui reste incertain, dit franchement

| point | état |
|---|---|
| les fréquences du `.dts` (26 MHz timebase, 800 MHz CPU) | viennent des tables du noyau T110, **pas mesurées** ici |
| `ranges` = 16 Mio autour de `0xF8000000` | couvre le MPcore ; tout le reste passe par des adresses absolues dans les pilotes |
| la RAM `0x80000000 + 0x40000000` | 1 Gio, cohérent avec le SM-T110 |
| le build avec cette board | **pas encore lancé** : il faut le SDK macOS |
