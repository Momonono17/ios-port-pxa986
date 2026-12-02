# Le déblocage : notre code tourne sur la tablette

`boot-fb.img` (4096 octets) a été chargé par U-Boot et a **affiché à l'écran**.
C'est la première preuve que du code écrit dans ce dépôt s'exécute sur le
PXA986.

## Ce que le fichier dit, et qui change tout

| Champ | Valeur | Ce que ça signifie |
|-------|--------|--------------------|
| adresse du noyau | **`0x30000800`** | U-Boot (`fastboot boot`) ne charge pas à `0x10008000` : il charge à `0x30000000` + 2048 |
| taille du noyau | 1420 octets | un vrai noyau, pas un test de 132 octets |
| ramdisk / second | 0 / 0 | rien d'autre |
| tags | `0x10000100` | comme le noyau Samsung |
| page | 2048, en-tête v0 | comme le noyau Samsung |
| cmdline | vide | comme le noyau Samsung |
| tête du code | `04d09fe5` | `ldr r0, [pc, #4]` — du code ARM, pas de table de vecteurs, pas de zImage |

Trois conséquences :

1. **U-Boot n'est pas le bootloader Samsung.** Il charge où il veut, il ne
   vérifie pas de signature, il n'attend pas de tête de zImage. Le logo Samsung
   n'est donc pas une fatalité : c'est le S-Boot de Samsung qui refuse nos
   images, pas le matériel.
2. **On peut faire tourner du code sur la tablette aujourd'hui**, par
   `fastboot boot`, sans flasher et sans risque. C'est là qu'on débogue.
3. **Ce chemin ne remplace pas le flash.** `fastboot boot` charge en RAM : au
   redémarrage, tout disparaît. Pour un jour démarrer sans PC, il faudra soit
   que S-Boot accepte notre image, soit écrire notre propre chargeur (comme
   scion-boot, qui démarre après S-Boot).

## La question posée : « rendre la valeur d'U-Boot à Samsung »

L'idée est juste, et elle a deux formes possibles :

- **faire signer notre noyau** comme Samsung le ferait — non : la clé n'est pas
  publique, et c'est précisément ce que le contrôle protège ;
- **faire croire à S-Boot qu'il démarre U-Boot**, et lui donner notre code —
  c'est la voie praticable : si S-Boot lance U-Boot sans le vérifier (ou si
  U-Boot est déjà dans la partition `boot`/`recovery` et nous laisse la main),
  alors notre noyau peut être chargé par U-Boot, pas par S-Boot.

C'est exactement le modèle de scion-boot : garder le chargeur du constructeur
en dessous, et démarrer après lui.

## Ce qu'il faut faire maintenant

1. **Débloquer le LCD par le chemin qui marche** : `fastboot boot` avec le
   `fb-test`, en repartant des offsets du noyau T110 (`0x00F4`, `0x00FC`,
   `0x0104`, `0x0190`) et de la dalle 1024×600.
2. **Mesurer** ce qu'U-Boot laisse : adresse du framebuffer, format de pixel,
   état du contrôleur. Le test affiche déjà les registres à l'écran : c'est la
   source de vérité.
3. **Puis** porter ça dans le noyau (et non l'inverse).
