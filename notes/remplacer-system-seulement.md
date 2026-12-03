# Remplacer `system` uniquement — le plan minimal

Décision : on ne touche **pas** à la table de partitions. On réutilise la
partition `system` existante pour y mettre le système Darwin. Tout le reste
(`boot`, `recovery`, `data`, `cache`, `hidden`, param) reste intact.

## Pourquoi c'est la bonne approche

| Ce qu'on gagne | Pourquoi |
|----------------|----------|
| **Aucun risque de brique** | la table n'est jamais réécrite ; S-Boot trouve toujours ce qu'il cherche |
| **Retour arrière trivial** | `fastboot flash system system.img` ou Odin, et Android revient |
| **Assez de place** | `system` fait ~1 Go sur cette tablette, largement de quoi tenir un userland |
| **Le filet de sécurité reste** | `data` et `boot` intacts = Android peut encore démarrer |

## Ce que ça implique sur le format

- La partition `system` est en **ext4**. Pour un système Darwin, deux choix :
  - **garder ext4** et écrire un lecteur ext4 dans notre code : beaucoup de
    travail, mais aucun outil Apple nécessaire ;
  - **reformater en HFS+** : le format que lit XNU/iOS 9, mais il faut un
    formateur HFS+ qui tourne sur la tablette (ou formater depuis le PC avant
    de flasher l'image).
- **Pas d'APFS** : iOS 9 ne le lit pas.

## L'ordre des opérations

1. Lire la table (déjà outillé : `tools/dumptable.sh` + `tools/partition.py`)
   et **noter la taille exacte de `system`**.
2. Sauvegarder `system` tel quel :
   `adb exec-out dd if=/dev/block/mmcblk0p<X> | gzip > system-orig.img.gz`
   (ou la ROM stock Odin, qui contient déjà `system`).
3. Construire l'image du système Darwin **à la taille de `system`**.
4. `fastboot flash system darwin-system.img`.
5. Démarrer par `fastboot boot` pour tester, avant de toucher à `boot`.

## Ce qui manque encore

Un **lecteur ext4** (ou un formateur HFS+ côté PC) et le contenu à mettre dans
`system`. Le contenu, c'est le userland : `userland/hello`, `probe`, `demo`,
puis la Libc.

## Décision à prendre

**ext4 ou HFS+ pour `system` ?**

- ext4 : on garde le format existant, on écrit un lecteur ext4 dans notre code
  (module `userland/ext4/`). Plus de code, zéro outil externe.
- HFS+ : format natif d'iOS 9, mais il faut le créer depuis le PC et le noyau
  doit le lire (driver HFS+ à écrire de toute façon).

Dans les deux cas il y a un driver à écrire. La différence est **où** on place
l'effort : ext4 = lecteur simple et bien documenté ; HFS+ = format Apple, mais
spécification publique et arborescence B-tree plus lourde.
