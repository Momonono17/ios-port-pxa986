# Build XNU pour le PXA988, sur GitHub

Le noyau n'est plus compilé dans un Codespace : `.github/workflows/build-xnu-hd2.yml`
lance `tools/xnu/build-all.sh` sur un runner GitHub, et garde le journal **et** le
noyau en artefact. Un run raté ne coûte plus une session.

- **Où** : Actions → `build-xnu-hd2` → Run workflow (branche `pe/mmio-cortexa9`).
- **Sortie** : `~/ios-port/build/xnu/obj/DEBUG_ARM_PXA988/mach_kernel`, joint à l'artefact
  `xnu-pxa988-<numéro de run>` avec `/tmp/build-all.log`.
- **Durée** : quelques dizaines de minutes sur un runner (4 cœurs), plafond 350 min.

## Ce que le run a appris (et ce que ça a corrigé)

| Run | Ce qui a arrêté | Cause réelle | Correction |
|---|---|---|---|
| `47509731729` | `E: Unable to locate package libkqueue-dev` | `apt-get install a b c` sort en 100 si **un** nom est inconnu, et n'installe **rien**. Ces deux paquets n'existent pas en 24.04. | installation paquet par paquet, les optionnels signalés, les obligatoires vérifiés après |
| `47509946694` | `get-tcsh` → exit 1 | `apt-get download tcsh` → `apt-get` sans privilèges | `apt-get download` (télécharge sans root) |
| `47510246938` | `install: cannot stat .../tcsh-root/bin/tcsh` | Ubuntu met tcsh dans `usr/bin/`, `/bin` vient d'un lien *usrmerge* absent du `.deb` | `find` du vrai binaire dans l'arbre décompressé |
| `47510573147` | rien — **vert** | | `mach_kernel` 8,3 Mio, `Mach-O armv7`, symboles PXA988 présents |

Les trois erreurs venaient du **script**, pas du noyau : cctools, libdispatch et
xnu-deps compilent proprement sur le runner.

## Pourquoi un runner et pas un Codespace

Le Codespace s'arrête, la session se perd, et le prochain run repart d'un état
inconnu. Sur un runner, chaque run part d'une machine neuve : un échec est la
faute du code, pas d'un reste d'état. C'est ce qui a permis de voir les trois
causes ci-dessus en moins de vingt minutes.

## Premier noyau produit : run `47510573147`, vert

```
-rwxr-xr-x  8301876  mach_kernel
Mach-O armv7 executable, flags:<NOUNDEFS|PIE>
cefaedfe 0c000000        (MH_MAGIC, CPU_TYPE_ARM, CPU_SUBTYPE_ARM_V7F = Cortex-A9)
```

Le board est dedans, pas seulement accepté par la config :

```
805975c0 T _PE_init_SocSupport_stub
80597320 T _PXA988_framebuffer_init
805960fc T _PXA988_get_timebase
80596d8e T _PXA988_handle_interrupt
80596bd2 T _PXA988_interrupt_init
8059668a T _PXA988_timebase_init
805979f2 t _PXA988_uart_init
80595ef4 T _pxa988_debug_putc
80580fe4 T __Z19ios7lab_register_sdP9IOService
```

Copie dans `out/mach_kernel.debug.pxa988` (8 301 876 o, sha256 `45f692f777e58c66…`).
`NOUNDEFS` = aucun symbole non résolu : le lien est complet, ce n'est pas un objet
à moitié lié.

## Release, pour la tablette : run `47511829280`, vert

Même recette, configuration `release` :

```
mach_kernel  6 209 108 o   Mach-O armv7 executable
cefaedfe 0c000000          (MH_MAGIC, CPU_TYPE_ARM, CPU_SUBTYPE_ARM_V7F)
sha256 a1c3e7b1e14c7f1f…
```

`out/mach_kernel.release.pxa988`. Le debug (8,3 Mio) porte les symboles et parle
au port série ; le release (6,2 Mio) est celui qui a une chance de booter sans
qu'on lui parle.

Le premier run release (`47511410280`) a compilé le noyau mais n'a joint que le
log : l'étape d'upload cherchait `obj/release_ARM_PXA988`, le build écrit
`obj/RELEASE_ARM_PXA988`. Le nom est maintenant calculé une fois et passé par
`GITHUB_ENV`.

## L'image à flasher : `test/boot-xnu-pxa988.img`

```
6 215 680 o  sha256 0fd55cdc55e460e0…
header v0 "ANDROID!", 2048 o/page
kernel  6 209 108 o à 0x10008000
cmdline 'console=ttyS2,115200 rd=disk0s2 -v'
relecture du header : OK
```

Pas de ramdisk, volontairement : le noyau doit trouver sa racine lui-même, et un
ramdisk Android enverrait le bootloader sur un init Linux. `rd=disk0s2` = la
racine iOS sur la carte SD ; `-v` garde le log de boot bavard.

Flasher : `fastboot flash boot test/boot-xnu-pxa988.img`, ou TWRP → Install →
Install Image → Boot. Revenir en arrière : reflasher le `boot` d'origine.

**Ce que cette image ne contient pas** : ni chargeur, ni device tree. Le noyau
est un Mach-O, pas un binaire Linux : le bootloader Android ne saura pas le
démarrer tel quel. Le prochain morceau est donc le chargeur (`GoyaDarwinBoot`),
pas une retouche de l'image.

## Ce qui reste

1. Le noyau existe ; ce qui n'est **pas** fait : le faire démarrer. Il faut un
   chargeur (l'EFI `GoyaDarwinBoot`), un device tree, et un `boot.img` Android qui
   l'embarque — `tools/make_bootimg.py` sait déjà faire le `boot.img`.
2. `release arm pxa988` (non-debug) pour la tablette : le debug parle au port
   série, pas à l'écran.
3. Relire `/tmp/build-all.log` à chaque échec : c'est la seule trace qui reste du run.
