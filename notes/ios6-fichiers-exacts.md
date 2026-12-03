# iOS 6.1.3 pour la T110 : les valeurs exactes, lues dans l'IPSW

L'IPSW `iPad2,1_6.1.3_10B329_Restore.ipsw` a été ouvert et lu. Voici ce qu'il
contient, sans approximation.

## Le root filesystem

| | |
|---|---|
| nom dans l'IPSW | **`048-2634-005.dmg`** |
| taille | **803 633 664 octets** (766 Mio) |
| sha256 | `e5638e8e6bf4b93448c0c860e83950310dc4aa0df0d85ee902454a3d53a9c170` |
| magie | **`encrcdsa`** → chiffré FileVault, il faut la clé |
| clé vfdecrypt | `70f5ac054bf50a522fd39071f6acbd92954804599c1507b881d7d9c4026005e3867bfab0` |

Source de la clé : `api.ipsw.me/v4/keys/ipsw/iPad2,1/10B329`, entrée
`RootFileSystem`. Elle est publique et liée à cette révision ; ce n'est pas un
secret, mais on ne la met pas dans le dépôt (elle ne nous appartient pas).

Les deux autres `.dmg` de l'IPSW sont les ramdisks (restore ≈ 10 Mo), **pas**
le root. Ne pas se tromper : `048-2516-005.dmg` et `048-2679-005.dmg` sont petits.

## Vérifier que tu as le bon fichier

```powershell
Get-FileHash .\iPad2,1_6.1.3_10B329_Restore.ipsw -Algorithm SHA256
```
≈ 832 740 317 octets. Le `.dmg` extrait doit faire exactement 803 633 664 octets
et son sha256 doit être celui du tableau.

## Ce qu'il ne faut PAS faire

- committer l'IPSW (800 Mo, GitHub refuse au-delà de 100 Mo — c'est arrivé, le
  push a été rejeté, et le fichier est maintenant dans `.gitignore`) ;
- confondre les trois `.dmg` ;
- prendre la clé d'une autre révision (10B329 ≠ 10B141).

## La suite

`prepare-rootfs.ps1 -Ipsw <ipsw> -Dmg 048-2634-005.dmg -Key <clé>` — ou le
workflow `prepare-ios-root` en CI, qui fait le décryptage sur Linux.
