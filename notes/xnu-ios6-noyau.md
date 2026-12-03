# Le noyau XNU d'iOS 6 : ce qu'on assemble, et où on en est

Objectif : un noyau qui démarre sur la T110 et monte le rootfs iOS 6.1.3 depuis
la carte. Ce n'est pas un noyau à écrire de zéro — c'est un noyau à **assembler
et à porter**. Ce fichier dit exactement quoi, d'où, et dans quel ordre.

## 1. La base : darwin-on-arm/xnu (vérifié, clone réel)

⚠️ **Correction** : `github.com/winocm/xnu-hd2` **n'existe plus** (404, vérifié).
Le dépôt vivant est celui de l'organisation :

| | |
|---|---|
| dépôt | `github.com/darwin-on-arm/xnu` (branche `master`, cloné et lu) |
| `osfmk/arm/` | **présent** : `PlatformConfigs.h`, `arm_init.c`, `arm_vm_init.c` |
| plateformes déjà prévues | MSM8960, S5L8920X/8922X/8930X, OMAP3430/335X/3530, ARMPBA8, Raspberry Pi |
| à ajouter | **PXA988** (c'est le patch de goya) |
| cible | ARMv7, 32 bits |

C'est la **même base** que celle de goya. C'est pour ça qu'ils peuvent booter un
userland iOS 6 : le noyau et le userland parlent le même dialecte.

## 2. Ce qu'on ajoute : le patch PXA988

`patches/xnu-hd2-pxa988.patch` de goya, **6 757 lignes**, découpé ainsi :

| fichier touché | lignes | rôle |
|---|---|---|
| `osfmk/arm/PlatformConfigs.h`, `arm_init.c`, `arm_vm_init.c` | ~250 | la plateforme PXA988 dans XNU |
| `IOS7GoyaDisplay.cpp` | 852 | écran + service d'affichage |
| `IOS7GoyaSDHC.cpp` + `goya_sdcore.inc` | 1 663 | carte SD (repris de Windows RT) |
| `IOS7GoyaTouch.cpp` | 805 | tactile BT532 |
| `IOS7GoyaAMFI.cpp`, `IOS7GoyaKeyStore.cpp` | 430 | contournement signature/keystore |
| `bsd/kern/*`, `bsd/vm/*` | ~600 | compatibilité ABI iOS |
| le reste | ~2 100 | IOKit, makedefs, cpufunc |

## 3. Ce qu'il faut pour compiler (Linux, en CI)

C'est là que ça coince pour un PC Windows, et la solution est simple : **on
compile en CI**, pas chez toi.

1. **toolchain** `arm-none-eabi` + clang hôte ;
2. **outils hôte XNU** : `migcom`, `setsegname`, `kextsymboltool`, `unifdef`
   — ils se compilent (`scripts/build-xnu-deps.sh` de goya, patch
   `xnu-hd2-linux-build.patch` qui corrige les tailles ILP32 et un bug de
   `va_list` dans `migcom`) ;
3. **`xcrun` factice** : XNU appelle `xcrun` ; un shim de 5 lignes suffit ;
4. `make TARGET_CONFIGS="debug arm pxa988"`.

## 4. L'ordre des étapes, et où on en est

| # | étape | état |
|---|---|---|
| 1 | récupérer xnu-hd2 | à faire (clone, ~1 Go) |
| 2 | appliquer `xnu-hd2-linux-build.patch` | à faire |
| 3 | compiler les outils hôte | **le vrai premier test** |
| 4 | appliquer `xnu-hd2-pxa988.patch` | à faire |
| 5 | compiler le noyau | à faire |
| 6 | booter jusqu'à `login:` | l'objectif |

**Rien de tout ça ne peut se faire sur le PC de l'utilisateur** : c'est du Linux,
du clang et 1 Go de sources. Ça se fait en **GitHub Actions**, où le runner est
un Ubuntu gratuit.

## 5. La première chose que je construis

Un workflow `build-xnu.yml` qui :

1. clone `xnu-hd2` à la bonne révision ;
2. applique les deux patches ;
3. compile les outils hôte ;
4. compile le noyau pour `pxa988` ;
5. publie `mach_kernel` en artefact.

Si l'étape 3 casse, on le saura en 10 minutes et on corrige le patch. C'est
exactement comme ça que goya a démarré (`logs/build-xnu.log` dans leur dépôt).
