# Flasher l'image sur la tablette (SM-T110 / SM-T113)

L'artefact `pe-pxa986-<sha>` du workflow GitHub contient `boot.img` (et
`pe.bin`). **C'est `boot.img` qui s'installe**, sur la partition **Boot**.

> « Ça bloque sur Galaxy Tab 3 Lite T110 » a plusieurs causes possibles. Cette
> page les prend dans l'ordre : la plus probable d'abord.

## 1. Le fichier n'a pas été pris pour une image (le piège n°1)

Dans TWRP, le bouton **Install Image** est en bas à droite de l'écran
*Install*. Si on reste sur l'écran normal, TWRP ne montre que les `.zip` :
`boot.img` n'apparaît pas, et on croit que le fichier est mauvais.

    TWRP → Install → bouton "Install Image" (en bas à droite)
         → sélectionner boot.img
         → cocher uniquement "Boot"
         → Swipe to confirm

Ensuite TWRP demande la partition : **Boot** (surtout pas Recovery ni System).

## 2. Le fichier est arrivé corrompu ou renommé

- Il doit s'appeler exactement `boot.img` (certains transferts ajoutent
  `.bin` ou `.img.img`).
- Taille attendue : **14336 octets** pour la version avec LCD.
- Vérifie-le depuis un PC : `python3 tools/make_bootimg.py --help` n'est pas
  nécessaire, mais `boot.img` doit commencer par les octets `ANDROID!` :

      head -c 8 boot.img     →  ANDROID!

## 3. Le bootloader refuse le noyau (écran noir immédiat, retour au bootloader)

Le noyau est chargé mais ne démarre pas. Vérifier dans l'ordre :

- **l'adresse** : l'en-tête dit `0x10008000`, c'est l'adresse que ce
  bootloader utilise pour le kernel ;
- **le `cmdline`** : celui de l'image est
  `console=ttyS2,115200 androidboot.hardware=pxa986` ; un bootloader qui
  impose sa propre ligne peut la remplacer, ce n'est pas bloquant ;
- **la taille** : 6556 octets, largement sous la limite de la partition.

## 4. La tablette refuse de démarrer du tout (bootloop, logo Samsung)

C'est le cas où il faut revenir en arrière **tout de suite** :

    TWRP → Restore → la sauvegarde "Boot" faite avant le flash

Si TWRP n'est plus accessible : Odin + le firmware d'origine SM-T110
(fichier `.tar.md5`, case AP), en mode Download (Volume bas + Home + Power).

## 5. Aucun message, écran noir, et rien sur le port série

Le noyau n'est peut-être pas en cause : le port série de cette tablette n'est
pas exposé sur un connecteur. Deux options :

- **le port USB** : il faut `androidboot.serialconsole` / un câble OTG qui
  expose l'UART — la tablette ne fait pas OTG, donc c'est un point de soudure
  sur la carte mère, pas une option logicielle ;
- **l'écran** : il faut le pont VX5B3D et le rétroéclairage (voir
  `notes/ecran.md`), que le noyau ne pilote pas encore.

Autrement dit : tant que l'écran et la série ne sont pas là, « ça bloque » se
diagnostique par élimination, en commençant par les points 1 et 2.

## Ce que le noyau affiche sur le port série

    PXA986 platform expert
    console: uart @... baud 57600 ...
    cpu: id=... periphbase=...
    uarts: ...
    probe: ...
    lcd: up, 800x480, framebuffer @11000000 pitch 1600
    lcd: colour bars drawn

Si la ligne `lcd:` manque, le noyau s'est arrêté avant — c'est le point 3.
