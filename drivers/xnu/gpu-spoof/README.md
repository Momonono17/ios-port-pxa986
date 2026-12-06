# GPU spoofer (faux accélérateur Apple, backend remplaçable)

Statut : **squelette écrit, jamais compilé, jamais lancé.** À compiler comme
`IOS7GoyaDisplay` (dans le noyau xnu-hd2, voir `tools/xnu/patches`).

## But

L'userland iOS 9 (`backboardd`, `SpringBoard`, QuartzCore, OpenGLES) cherche au
démarrage un accélérateur Apple dans le registre IOKit : celui de l'iPad2,1 est
un PowerVR SGX543MP2 (`IMGSGX543`, famille `IOAccelerator`). Ici le vrai GPU est
un Vivante (galcore, probablement GC500/GC1000, à confirmer par le registre de
l'ID sur la tablette : voir `notes/registres-pxa986.md`).

Le spoofer publie donc un service qui **se présente** comme le GPU Apple, et
route les appels vers un **backend** qu'on remplacera :

| Backend | État | Ce qu'il fait |
|---------|------|---------------|
| 0 `null` | squelette | accepte les appels, ne dessine rien |
| 1 `cpu` | à faire | composition logicielle vers le framebuffer `0x17000000` |
| 2 `vivante` | à faire | pilote galcore réel (le « vrai GPU » prévu) |

Le backend se choisit à l'amorçage : argument `goya_gpu=0|1|2`.
Le reste (le faux nom Apple) ne change pas quand on change de backend.

## Limite (à savoir)

Les bibliothèques d'iOS 9 (`libGLProgrammability`, `GLEngine`, `IMGSGX543GLDriver`)
produisent des commandes **au format PowerVR**. Un faux nom évite que iOS
s'arrête, mais ne suffit pas à dessiner : il faut un backend qui sait traiter
ces appels (soit les ignorer et composer en logiciel, soit les traduire vers
Vivante). C'est la partie lourde, après le userland iOS 9.

## Fichiers

- `GoyaGPUSpoof.cpp` : service IOKit `IMGSGX543` + client utilisateur minimal.
- Le nœud correspondant dans le device tree est `/arm-io/gpu` (à ajouter à
  `devicetree/goyawifi.dtsi` quand on testera).
