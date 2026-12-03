# Peut-on flasher un vrai iOS sur la T110 ? Non — et voilà pourquoi, précisément

Ce n'est pas un manque de travail. C'est une impossibilité de nature, et il faut
la regarder en face une fois pour ne pas brûler des semaines.

## 1. Un iOS n'est pas une image qu'on copie

Un iPhone stocke son système en **deux parties** :

| partie | contenu | où |
|---|---|---|
| kernelcache | le noyau XNU compilé, signé | partition `kernelcache` (Img3, chiffré) |
| root filesystem | iOS complet : SpringBoard, Safari, UIKit… | **partition APFS chiffrée** |

Pour démarrer, le **bootrom** de l'iPhone vérifie une chaîne de signatures
matérielles (SHSH) que seul Apple peut produire. Aucun iPhone ne démarre un
système non signé. Copier ces fichiers sur une autre tablette ne les rend pas
exécutables : ils sont signés **pour ce matériel**, et le format APFS + les clés
de déchiffrement sont liés au Secure Enclave.

## 2. Le binaire est compilé pour un autre processeur

Le kernelcache déchiffré est compilé pour **`s5l8950x` (Apple A6)**, pas pour le
Cortex-A9 du PXA986. Ce n'est pas une question de drivers à réécrire : les
instructions, les adresses, la gestion mémoire, les timers, le contrôleur
d'interruption sont ceux d'un A6. Un binaire ne se « porte » pas comme ça — il
se **recompile**, avec les sources et le bon toolchain.

## 3. Les sources de l'essentiel ne sont pas publiques

Apple publie `xnu` (le noyau) mais **pas** :
- UIKit, SpringBoard, Safari — la partie que l'on voit ;
- `osfmk/arm` pour `xnu-3248` (iOS 9) — vérifié tag par tag : la couche ARM
  n'apparaît qu'à partir de `xnu-4570` (iOS 10) ;
- les frameworks, les services, le rendu graphique.

Même avec un noyau qui démarrerait, il n'y aurait **aucun** SpringBoard à lancer.

## 4. Ce que ça veut dire concrètement

| ce qu'on veut | faisable ? |
|---|---|
| flasher un iOS 9 d'iPhone sur la T110 | **non** — signature matérielle + APFS + A6 |
| recompiler XNU pour Cortex-A9 et démarrer | oui, à terme : c'est le travail en cours |
| avoir Safari / SpringBoard dessus | **non** sans les sources Apple |
| avoir un système Darwin 32 bits qui affiche, répond, lit un disque | **oui** — c'est la cible réelle |

## 5. La seule vraie voie

```
bootloader (U-Boot) -> platform expert -> noyau Darwin -> userland
                                                          ├─ libc
                                                          ├─ gfx / UI
                                                          └─ apps (à écrire)
```

C'est exactement ce que le dépôt construit. Le plafond est **Darwin avec un
userland complet écrit par nous**, pas iOS. Le kernelcache ouvert sert de
**référence** pour écrire les bons appels noyau, pas d'image à flasher.

Toute personne qui affirme le contraire vend quelque chose.
