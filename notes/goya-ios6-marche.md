# goya-ios-port : iOS 6 tourne sur cette tablette — ce qu'il faut copier

Source lue : `github.com/jakaco/goya-ios-port` (clone complet, 120 runs de logs
sur la tablette). Ce n'est pas une promesse, c'est un état de fait vérifiable
dans `logs/device/run120/boot-0001-crash.txt`.

## Ce qui marche déjà, prouvé par les logs

```
[285.16] exectrace: load_machfile
[285.18] exec_mach_imgact: mach_header = 1000
[285.23] exectrace: exec_activate_image
[291.33] goyatouch: 9500 polls, INT low in 212, 20 reports
[300.00] PE_PXA988: pxa_save_after reached, saving the log and resetting
```

- **iOS 6.1.3 (10B329) démarre jusqu'à `login:` en 23 s** (MILESTONE5) ;
- launchd, dyld, le shared cache Apple, fsck, `mount -uw /` : les vrais ;
- syslogd, notifyd, configd, mDNSResponder, lockdownd, powerd tournent ;
- **microSD lue par XNU** (driver `IOS7GoyaSDHC`), root en HFS+ sur `disk0s2` ;
- **tactile qui remonte des rapports** (driver `IOS7GoyaTouch`) ;
- second cœur démarré et parqué (`cpu1.txt`).

## Pourquoi ça marche alors que j'avais dit non

Ce que j'ai écrit dans `notes/verite-ios9-flash.md` reste vrai : un kernelcache
**signé d'iPhone** ne démarre pas. Mais ce n'est pas ce qu'ils font :

| | iOS 9 d'iPhone | goya-ios-port |
|---|---|---|
| noyau | kernelcache signé, A6 | **XNU recompilé** (darwin-on-arm, Darwin 13) |
| vérif signature | bootrom Apple | **aucune** — U-Boot/UEFI ne vérifie rien |
| root | APFS chiffré | **rootfs iPad 2 déchiffré**, HFS+, sur la carte SD |
| userland | SpringBoard iOS 9 | **vrai userland iOS 6.1.3 d'iPad 2** |

Le root filesystem iOS est **lisible et copiable** une fois déchiffré (clés
publiques par appareil), et le noyau est **le nôtre**, donc pas de signature.
C'est la voie qui contourne les deux murs que j'avais identifiés.

## Les 4 briques à porter, et où elles sont

| brique | fichier dans le patch (6 757 lignes) |
|---|---|
| plateforme PXA988 | `osfmk/arm/PlatformConfigs.h`, `arm_init.c`, `arm_vm_init.c` |
| affichage | `IOS7GoyaDisplay.cpp` (852 lignes) |
| stockage SD | `IOS7GoyaSDHC.cpp` + `goya_sdcore.inc` (1 663 lignes, repris de goyasdhc) |
| tactile | `IOS7GoyaTouch.cpp` (805 lignes) |
| + AMFI/KeyStore | `IOS7GoyaAMFI.cpp`, `IOS7GoyaKeyStore.cpp` (contournement des contrôles Apple) |

## Ce que ça change pour notre dépôt

1. **Arrêter d'écrire un platform expert from scratch.** `pe-pxa986/` a servi à
   apprendre le matériel ; le travail utile est maintenant de **porter ce patch**.
2. Le vrai plafond n'est plus « Darwin nu » : c'est **iOS 6.1.3 avec SpringBoard**,
   une fois `BKDisplayStartWindowServer()` satisfait (c'est exactement le blocage
   actuel de run 120).
3. Le blocage restant est **le GPU** : pas de driver Vivante GC1000 côté Apple →
   il faut un chemin OpenGL ES logiciel pour SpringBoard.

## Prochaine étape concrète

Lire `MILESTONE5.md` en entier (le blocage `No window server display found`), puis
`IOS7GoyaDisplay.cpp`, et voir si le notre (`drivers/xnu/lcd/pxa986_lcd.c`) peut
servir de base au service d'affichage XNU plutôt que de rester un test.
