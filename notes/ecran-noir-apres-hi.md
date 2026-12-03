# « HI » s'affiche, puis écran noir : le diagnostic

Ce n'est pas un crash du processeur. C'est le **`console_clear()` de l'étape 2
qui passe avant que l'écran ait eu le temps de montrer quoi que ce soit** —
et un `console_clear` écrit dans une mémoire qui n'est **pas** celle qu'on
croit.

## Ce que fait le code, exactement

    console_clear(NOIR)        <- efface 1024x600x4 octets à 0x17000000
    console_write("HI", ...)   <- écrit HI par-dessus
    spin(40 000 000)           <- attente : HI reste affiché  (c'est ce qu'on voit)
    console_clear(NOIR)        <- étape 2 : efface TOUT
    console_write("PXA986 ...") <- écrit le texte de la console
    spin(20 000 000)
    console_clear(NOIR)        <- étape 3 : efface TOUT
    ... compteur ...

Si l'étape 2 échoue (ou si son écriture part ailleurs), on voit : **HI, puis
noir, pour toujours**. C'est exactement le symptôme.

## Les trois causes possibles, par ordre de probabilité

1. **Le framebuffer n'est pas à `0x17000000`.** C'est la région *réservée* que
   le test LCD a lue, mais U-Boot peut avoir allumé le contrôleur LCD sur une
   autre adresse. Le « HI » marche parce qu'il est écrit au centre et que le
   contrôleur lit peut-être là — ou parce que l'affichage de U-Boot lui-même
   n'est pas encore effacé.
2. **La taille est fausse.** 1024×600×4 = 0x258000. Si le panneau est en
   16 bits (RGB565), l'effacement de 2,3 Mo déborde sur la mémoire voisine et
   écrase… le code en cours d'exécution. Le CPU s'arrête net : écran noir, pas
   de compteur.
3. **Le CPU plante après l'étape 1** (pile, cache, exception). Le « HI » reste
   affiché, puis rien.

## Ce qu'il faut changer dans le code

Un test qui ne peut pas produire d'écran noir : **ne jamais effacer ce qu'on ne
comprend pas encore**, et afficher des marqueurs de progression.

- écrire un **petit carré** dans un coin avant chaque étape, de couleur
  différente : si le carré apparaît, l'étape a été atteinte ;
- **ne pas** appeler `console_clear` au début : dessiner par-dessus ;
- écrire **un seul mot à la fois**, en haut à gauche, sans effacer ;
- afficher la valeur du pointeur de pile et l'adresse où le code tourne : ça
  dit si on est à `0x30000800` ou `0x10008000`.

## Le vrai test : où est le framebuffer ?

Le contrôleur LCD dit où il lit. Il suffit de lire **`LCD_CFG_GRA_START_ADDR0`
(`0xD420B000 + 0x00F4`)** et de l'afficher à l'écran. Si ce n'est pas
`0x17000000`, c'est la réponse — et c'est pour ça que l'étape 2 écrit dans le
vide.

C'est ce que fait le test ci-dessous.
