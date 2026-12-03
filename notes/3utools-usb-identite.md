# Faire voir la tablette comme un iPad dans 3uTools : ce qu'il faut, vraiment

Question posée : un driver USB pour que 3uTools détecte la tablette comme un
iPad. Réponse honnête : **c'est le dernier des problèmes, et il ne débloque
rien tout seul.**

## Ce que 3uTools regarde, dans l'ordre

1. **Un périphérique USB Apple** : VID `0x05AC` (Apple), PID selon le mode
   (`0x1227` = mode récupération, `0x12A8` ou `0x12AB` = DFU/normal).
2. **Le protocole `usbmuxd`** : un multiplexeur, puis `lockdownd` qui répond en
   **plist binaire** sur un canal chiffré (SSL, certificat de l'appareil).
3. **Les valeurs d'identité** : `ProductType` (`iPad2,1`), `ProductVersion`
   (`6.1.3`), `BuildVersion`, `UniqueDeviceID`, `SerialNumber`.
4. **Un appareil réel derrière** : dès qu'il veut installer, sauvegarder ou
   afficher l'écran, il exécute des binaires iOS.

## Ce qu'il faut donc écrire, dans l'ordre

| # | pièce | où | effort |
|---|---|---|---|
| 1 | contrôleur USB *device* (OTG/DWC) sur PXA986 | XNU, driver IOKit | **gros** — aucun code existant |
| 2 | classe USB : `AppleUSBEthernet`/`usb-mux` | XNU | moyen |
| 3 | `usbmuxd` + `lockdownd` côté userland | userland iOS | **fourni par iOS** si on boote iOS |
| 4 | identité `iPad2,1` / `6.1.3` | plist | trivial **une fois 3 fait** |

Autrement dit : **l'identité iPad est une ligne de configuration**, mais elle ne
sert à rien tant que 1 et 3 n'existent pas. Or 3 vient **gratuitement** avec un
userland iOS — c'est exactement ce que goya a fait.

## La vérité sur l'ordre

```
noyau qui boote  ->  userland iOS 6  ->  usbmuxd/lockdownd (fournis)
                                              |
                                              v
                                   3uTools voit un iPad
```

Mettre le driver USB en premier, c'est construire la sonnette avant la porte.

## Et iOS 7 pour l'UI ?

`ios7_compat.h` de xnu-hd2 fait tourner un userland iOS 7 sur un noyau Darwin 13
— **partiellement** : quelques appels Mach diffèrent (`mach_vm_size_t` 64 bits
côté iOS 7, 32 ici) et l'UI est plus lourde (blur, GL). C'est un objectif
réaliste **après** iOS 6 qui s'affiche, pas avant.

## Décision

1. installer iOS 6.1.3 sur la carte (l'installeur est écrit : `tools/ios6/`) ;
2. booter jusqu'à `login:` avec le noyau de goya ;
3. **alors** l'USB et 3uTools marcheront presque tout seuls ;
4. iOS 7 ensuite, iOS 9 jamais sans noyau Darwin 15.
