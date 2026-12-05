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

Les trois erreurs venaient du **script**, pas du noyau : cctools, libdispatch et
xnu-deps compilent proprement sur le runner.

## Pourquoi un runner et pas un Codespace

Le Codespace s'arrête, la session se perd, et le prochain run repart d'un état
inconnu. Sur un runner, chaque run part d'une machine neuve : un échec est la
faute du code, pas d'un reste d'état. C'est ce qui a permis de voir les trois
causes ci-dessus en moins de vingt minutes.

## Ce qui reste

1. `build-xnu-deps` et `get-tcsh` passent → lancer la compilation `debug arm pxa988`.
2. Lire la fin de `/tmp/build-all.log` dans l'artefact à chaque échec : c'est la
   seule trace qui reste du run.
3. Quand `mach_kernel` sort : `tools/xnu/scripts/inspect-kernel.sh PXA988` donne
   les segments et les symboles du board — la preuve que `pe_pxa988.c` est bien
   dans le binaire.
