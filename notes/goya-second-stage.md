# « Logo Samsung » puis reset : ce que c'est, et ce qu'il faut faire

Le logo puis un redémarrage, c'est le bootloader qui dit « ce noyau ne
démarre pas ». Ce n'est pas un plantage de notre code C : la plupart du temps
il n'a même pas été atteint.

## Ce que le noyau fait maintenant

Au tout début, avant tout driver qui pourrait se bloquer :

    boot: r2=<pointeur ATAG>
    boot: atags ok, mem ... serial ...     (ou "boot: no atag list")
    boot: second stage at 0x10F00000, calling it
    boot: second stage returned            (ou "boot: no second stage")

Ces lignes disent exactement où on en est. Mais **on ne les voit pas** : le
port série de la T110 n'est pas exposé. D'où l'étape suivante.

## Les trois causes possibles, par ordre de probabilité

1. **Le second stage manque.** Le `boot.img` d'origine de Samsung contient
   une petite ELF (« second ») que le bootloader charge à `0x10F00000` ; le
   noyau Android l'utilise. Notre `boot.img` n'en a pas. C'est la cause la
   plus probable du logo + reset.
2. **Les ATAG.** Si le bootloader ne passe pas de liste, le noyau ne connaît
   ni la taille de la RAM ni le numéro de série.
3. **Le format du `boot.img`.** En-tête v0, page 2048 : à vérifier contre
   celui de l'image d'origine (certaines images Samsung utilisent une autre
   page).

## Le plan, dans l'ordre

1. **Récupérer le `boot.img` d'origine de la T110** (firmware Samsung en
   `.tar.md5`, ou la sauvegarde faite dans TWRP). Le déposer ici : je le
   décompose et je récupère le second stage, les ATAG et la vraie page.
2. **Le remettre dans notre image** avec `tools/make_bootimg.py`, qui accepte
   déjà un `--ramdisk` : le second stage sera passé comme second/extra.
3. **Réessayer.** Si le logo disparaît, c'est qu'on est passés plus loin.

Sans ce fichier, tout ce qui suit se fait à l'aveugle : c'est le seul élément
qui transforme « logo puis reset » en un diagnostic.
