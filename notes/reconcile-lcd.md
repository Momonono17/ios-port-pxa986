# Réconciliation : les registres LCD, le framebuffer, et ce qui a été testé

Deux versions du même travail existent dans le dépôt. Il faut savoir laquelle
fait foi avant d'écrire une ligne de plus.

## Ce que dit la branche (commits `0aaeb56`, `4c46f89`)

- **Les offsets LCD « vérifiés »** viennent de `drivers/video/pxa168fb.h` du
  noyau T110 : framebuffer graphique à `0x00F4`, pitch à `0x00FC`, taille à
  `0x0104`, activation à `0x0190`. C'est plus crédible que mes offsets
  (`0x0020`, `0x0024`, `0x0058`) qui venaient d'un `pxa168fb` générique.
- **Le panneau serait un 1024×600** (FURUIER HSD070PFW3), pas 800×480 : c'est
  cohérent avec la photo de la tablette (ratio 4:3 arrondi, mais 1024×600 est
  le format de cette dalle).
- **U-Boot réserve `0x258000` octets à `0x17000000`** — soit 1024×600×4 — et le
  log de démarrage le dit. C'est très probablement le framebuffer que le
  bootloader a déjà allumé.
- Le test `pe-pxa986/fb-test/` a été **vérifié dans un émulateur ARM** contre
  quatre scénarios de registres simulés, plus un test hôte du code de dessin.
  **Pas sur la tablette.**

## Ce que ça change pour mon code

`pe-pxa986/drivers/lcd.c` (le mien) programme le contrôleur avec les **mauvais
offsets** et une **mauvaise résolution**. Il ne faut pas le garder tel quel :
soit on le réécrit avec les offsets du noyau T110, soit on supprime et on part
de `fb-test`.

`drivers/xnu/lcd/pxa986_lcd.c` a le même problème, en plus gros : il mélange
deux jeux d'offsets.

## Ce qu'on ne sait toujours pas

« Les tests LCD ont réussi » ne dit pas **où** ils ont réussi :

| Où | Ce que ça prouverait |
|----|----------------------|
| émulateur ARM | que le code ne plante pas, et que la logique est juste |
| U-Boot + `fastboot boot` | que **le CPU exécute notre code sur la tablette** — et ça, ce serait énorme : ça débloque tout le reste |
| TWRP (boot.img) | que le bootloader accepte notre image |

Le point du milieu est le plus important du projet. S'il y a un chemin
`fastboot boot` qui marche, **le logo Samsung n'est plus un mur** : on charge
notre code par fastboot, on affiche, on débogue, et on revient au `boot.img`
plus tard.

## À vérifier avant d'aller plus loin

1. Comment le test a été lancé sur la tablette : `fastboot boot`, TWRP, ou
   émulateur seulement ?
2. Si c'est `fastboot boot` : quelle commande exacte, et qu'a-t-on vu à
   l'écran ?
