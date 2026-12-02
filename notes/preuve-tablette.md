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
