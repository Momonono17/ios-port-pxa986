# « Toujours logo Samsung » : ce que ça élimine, et ce qui reste

## Ce qui est éliminé

Trois images différentes, même résultat :

| Image | Ce qu'elle contient | Résultat |
|-------|--------------------|----------|
| noyau complet (7268 o) | drivers, console, LCD, ATAG | logo |
| noyau + copie à `0x10000000` | même code, second point d'entrée | logo |
| smoke test (168 o) | 3 écritures GPIO et une boucle | logo |

Un noyau de 168 octets qui ne peut rien casser produit exactement le même
écran qu'un noyau de 7 Ko : **le contenu de l'image n'est plus la variable**.
Le bootloader ne va pas jusqu'à l'exécuter.

## Ce qui reste, par ordre de probabilité

1. **Le bootloader vérifie le noyau.** Les bootloaders Samsung de cette
   génération savent refuser un noyau non signé ou dont l'en-tête ne
   correspond pas. C'est cohérent avec tout ce qu'on observe.
2. **La fenêtre de chargement n'est pas la bonne.** L'en-tête dit
   `0x10008000`. Si le bootloader écrit ailleurs (ou ne lit pas
   `kernel_addr`), il n'y a rien à exécuter.
3. **La page de l'image.** En-tête v0, page 2048. Certaines images Samsung
   utilisent 4096 ou un en-tête différent : le décalage du noyau dans le
   fichier ne serait alors pas celui qu'on écrit.
4. **TWRP n'écrit pas la partition attendue.** Possible, mais TWRP affiche
   normalement une erreur s'il refuse d'écrire.

Les quatre se tranchent avec **le `boot.img` d'origine de la tablette**.

## Ce qu'il faut, concrètement

Le `boot.img` d'origine de la SM-T110, d'où qu'il vienne :

- firmware Samsung (`.tar.md5`, case AP dans Odin, ou archive trouvée en ligne) ;
- une sauvegarde TWRP de la partition *Boot* ;
- ou la sortie de `dd if=/dev/block/platform/.../by-name/boot of=/sdcard/boot.img`
  depuis un TWRP avec `adb shell`.

Avec ce fichier, je compare : magie, version d'en-tête, page, tailles,
adresses, `second`, `cmdline`, et le contenu du `second`. Les différences
seront la réponse.

## Ce qu'il ne faut pas faire en attendant

Arrêter de flasher. Chaque essai coûte un reboot et ne donne aucune
information nouvelle : le résultat est maintenant connu et stable. Rien ne
changera tant que le fichier de référence n'est pas là.
