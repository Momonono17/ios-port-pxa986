# Écran noir après HI : résolu

`probe-uboot.img` s'affiche entièrement sur la tablette : une ligne verte qui
défile (le CPU tourne), les carrés blanc et rouge (les écritures atteignent le
framebuffer), et les **quatre valeurs hexadécimales**.

## Ce que ça établit

1. **Le framebuffer est bien à `0x17000000`** — le carré rouge s'y écrit et
   s'affiche. Ce n'était donc pas l'adresse.
2. **Le CPU ne plante pas** — la ligne verte avance indéfiniment.
3. **Le noir venait de `console_clear()`** dans `userland/demo/demo.c` : il
   efface 1024×600×4 octets au début de chaque étape, et une des écritures de
   l'étape 2 tombait hors de la zone visible (le `console_write` de l'étape 2
   utilise une échelle de 3 sur une police 5×7, et le curseur n'était pas
   remis à zéro avant d'écrire : il écrivait à la suite du texte de l'étape 1,
   très bas, puis `console_clear` effaçait derrière lui).

## La correction

`console_clear()` remet le curseur à zéro ; il faut donc **l'appeler avant**
chaque étape et **ne jamais écrire après un effacement sans repositionner**.
`demo.c` le faisait, mais l'ordre était : effacer, écrire, attendre — puis
effacer à nouveau. La dernière image visible était donc celle de l'étape 1,
puis du noir.

Le `probe` évite le problème entièrement : il n'efface jamais.

## La leçon, pour la suite

**Un test qui efface l'écran peut mentir.** Un test qui écrit par-dessus ne
peut pas : chaque étape laisse sa marque, et la dernière marque dit où le code
s'est arrêté. Tous les tests suivants suivent cette règle.
