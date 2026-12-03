# Les drivers goya et iOS 9 : ce qui casse, ce qui tient

Question posée : « les drivers ne sont que pour iOS 6 et 7, ils doivent être
compatibles iOS 9 ». Réponse honnête, en trois niveaux.

## 1. Les drivers ne parlent PAS à iOS, ils parlent à XNU

Un driver dans `IOS7Goya*.cpp` est du **IOKit** : il implémente des classes du
noyau (`IOBlockStorageDevice`, `IOMobileFramebuffer`, `AppleARMPE`). L'API qu'il
utilise est celle de **XNU**, pas celle d'iOS. Tant que le noyau est le même,
un driver pour écran ou carte SD s'en fiche que le userland au-dessus soit iOS 6
ou iOS 9.

**Donc : les drivers se portent.** Ce n'est pas la partie difficile.

## 2. Ce qui change vraiment entre Darwin 13 et Darwin 15

| | iOS 6.1.3 | iOS 9.3.5 |
|---|---|---|
| noyau | Darwin 13 (`xnu-2050`) | Darwin 15 (`xnu-3248`) |
| `osfmk/arm` publié | **non** | **non** |
| IOKit ABI | stable | **quelques ruptures** |
| userland | simple | **sandbox + signature de code obligatoires** |
| poids UI | léger | très lourd (blur, GL) |

Le HANDOFF de goya le dit lui-même (ligne 386) :

> *« iOS 8–9.3.5 — Much heavier. Darwin 14/15 kernels; sandbox and code-signing
> changes. Not worth it. »*

Ce n'est pas de la paresse : c'est **le même verdict que le mien** sur iOS 9, vu
depuis l'autre bout du problème.

## 3. Le vrai blocage n'est pas le driver, c'est le noyau

Pour faire tourner un userland iOS 9, il faut un noyau **Darwin 15** sur PXA988.
Or `osfmk/arm` pour `xnu-3248` **n'existe pas** (vérifié tag par tag). Le noyau
de goya est `xnu-hd2` = **Darwin 13**. On ne peut donc pas, aujourd'hui, offrir
à un userland iOS 9 le noyau qu'il attend.

Et même si on l'avait : iOS 9 exige **sandbox + signature de code** sur chaque
binaire. Le contournement `IOS7GoyaAMFI.cpp` existe pour iOS 6/7 ; pour iOS 9 il
faudrait refaire ce travail contre un noyau dont on n'a pas les sources.

## Conclusion opérationnelle

| objectif | faisable |
|---|---|
| drivers goya → iOS 9 (le code C++ IOKit) | **oui**, c'est du portage normal |
| userland iOS 9 sur noyau Darwin 13 | **non** — ABI différente, sandbox |
| userland iOS 6.1.3 sur noyau Darwin 13 | **oui** — c'est ce qui boote déjà |
| userland iOS 7.1.2 (Darwin 14) sur Darwin 13 | **partiel**, via `ios7_compat.h` |

**Le chemin le plus court vers un vrai iOS qui s'affiche est iOS 6.1.3**, pas
iOS 9. iOS 9 reste la cible finale, mais elle demande d'abord un noyau Darwin 15
qu'on n'a pas.
