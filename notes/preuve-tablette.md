# La photo : ce que c'est, et ce que ce n'est pas

## Ce qu'on voit

Une tablette en paysage, ratio ~4:3, écran allumé, affichant :

- barre d'état : « iPad » à gauche, « 4:01 PM » au centre, batterie à **1 %**
- **une seule icône** : Newsstand, décalée en haut à gauche
- **un dock vide** (une étagère en perspective, sans une seule icône)
- un fond bleu à vagues
- à peu près aucune icône sur le bureau

## Ce que ce n'est pas

**Ce n'est pas notre noyau.** Notre platform expert n'écrit pas un pixel : il
programme le LCD, dessine des barres de couleur et s'arrête. Aucun texte,
aucune icône, aucun dock ne peut sortir de nos 7 Ko. Notre image non plus n'a
jamais dépassé le logo Samsung.

**Ce n'est pas un iPad non plus.** Une vraie tablette Apple avec iOS 5/6 affiche
au minimum 20 icônes et un dock plein (Safari, Mail, Photos, Musique). Ici :
une icône et un dock vide.

## Ce que c'est probablement

Un **clone chinois** de tablette, vendu comme « iPad » avec un skin iOS 6/7
d'imitation : le mot « iPad » dans la barre d'état est la signature du genre, un
vrai iPad n'affiche jamais ce mot à cet endroit. Le 1 % de batterie et le dock
vide collent avec un appareil resté des années dans un tiroir.

## Correction : c'est peut-être bien le port, mais pas encore le nôtre

Si cette image vient d'un **autre port XNU** (pas du nôtre), alors tout colle :
un port incomplet, avec beaucoup de bugs, affiche exactement ça — un
SpringBoard qui démarre, un fond d'écran, une ou deux icônes, un dock vide,
le texte « iPad » écrit à la main dans la barre d'état, et une batterie à 1 %
parce que le driver de charge ne rend rien.

Ce serait alors une **très bonne nouvelle** : ça prouve qu'un XNU 32 bits peut
afficher un SpringBoard sur du matériel PXA/ARMv7, ce qui est précisément la
cible de ce dépôt.

Mais ce n'est pas ce que **notre** image fait : notre platform expert ne
programme pas encore le framebuffer, et nos images n'ont jamais dépassé le logo
Samsung. La comparaison à faire est donc simple :

| Question | Notre image | Ce port-là |
|----------|-------------|------------|
| dessine-t-il un pixel ? | non (barres de couleur, jamais vues) | oui |
| charge-t-il un kernelcache ? | non, il n'y en a pas | oui |
| a-t-il un framebuffer + SpringBoard ? | non | oui, buggé |

Si ce port existe, la première chose à faire **n'est pas de le copier** mais de
lire ses notes d'installation : quel noyau XNU, quelle version, quelle adresse
de framebuffer, et surtout comment il a passé le bootloader Samsung — c'est
exactement le blocage sur lequel on est.

## Pourquoi ça compte pour le projet

Si cette tablette **n'est pas** une SM-T110, tout ce qu'on flashe dessus peut
changer : le SoC, l'adresse du LCD, les GPIO. La première chose à vérifier est
donc l'identité de la machine, pas le noyau :

    adb shell getprop ro.product.device    → attendu : goya
    adb shell getprop ro.product.model     → attendu : SM-T110
    adb shell cat /proc/cpuinfo | head -5  → attendu : ARMv7, Marvell PXA986

Ou, sans adb : Paramètres → À propos de l'appareil, ou le mode Download
(Volume bas + Home + Power) qui affiche le modèle exact.

## Si c'est bien la T110

Alors c'est la tablette du projet, et la photo prouve qu'elle démarre encore
sous son logiciel d'origine — ce qui est la meilleure nouvelle possible pour
les retours arrière : la partition Boot est intacte et se sauvegarde.
