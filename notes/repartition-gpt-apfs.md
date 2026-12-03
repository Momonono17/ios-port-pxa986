# Recovery custom : GPT + APFS sur la tablette

## Ce que ça veut dire, concrètement

Un zip flashable dans TWRP qui lance un binaire armv7 de ce dépôt, lequel
réécrit la table de partitions de la carte (eMMC ou SD) en **GPT** et crée des
partitions **APFS**.

C'est la partie la plus dangereuse du projet, et pas pour une raison de code :
**une table de partitions mal écrite rend la tablette non démarrable**, y
compris en Android, y compris en recovery. Il n'y a pas de « annuler ».

## Les trois obstacles, dans l'ordre

### 1. APFS ne s'écrit pas depuis un programme armv7 maison

Le format APFS est **documenté par Apple** (`Apple File System Reference`,
public), mais :

- le conteneur APFS demande un **checksum Fletcher-64** sur chaque bloc, une
  arborescence d'objets, un espace de noms, des snapshots ;
- écrire un conteneur valide demande des milliers de lignes, et une seule erreur
  de checksum rend le volume illisible ;
- **APFS n'est pas lisible par XNU d'iOS 9** : iOS 9 utilise **HFS+**. APFS
  arrive avec iOS 10.3.

Créer de l'APFS pour y mettre iOS 9 est donc un contresens : le noyau visé ne
saurait pas le lire.

### 2. La table GPT doit rester compatible avec ce qui existe

La tablette démarre par **S-Boot**, qui lit une table **MBR/EBR** ou une table
Samsung propriétaire. Passer en GPT pur peut empêcher S-Boot de trouver
`boot`/`recovery` — et donc empêcher tout démarrage, y compris TWRP.

La voie sûre est une **GPT hybride** : GPT en tête de disque, MBR protégé
derrière, pour que S-Boot continue de voir ce qu'il cherche.

### 3. On ne sait pas encore où sont les partitions

Personne n'a encore lu la table réelle de cette tablette. Écrire une table
avant de l'avoir lue, c'est écrire à l'aveugle.

## Ce qu'il faut faire d'abord, et qui ne risque rien

**Lire** la table existante et la sauvegarder :

    dd if=/dev/block/mmcblk0 bs=512 count=34 of=/sdcard/table-orig.bin

Puis l'analyser hors de la tablette. Tant qu'on n'a pas ce fichier, toute
écriture est un pari.

## Le plan qui a un sens

| Étape | Risque | Réversible |
|-------|--------|-----------|
| 1. Lire et sauvegarder la table | aucun | — |
| 2. Écrire un **lecteur** GPT/MBR armv7 qui affiche la table à l'écran | aucun | — |
| 3. Créer les partitions sur la **carte SD**, pas sur l'eMMC | faible | oui (on reformate la SD) |
| 4. Formater en **HFS+** (pas APFS) pour iOS 9 | faible | oui |
| 5. Tenter la GPT sur l'eMMC | **élevé** | non |

L'étape 3 est celle qui donne un terrain de jeu : la SD est jetable, l'eMMC ne
l'est pas.

## Ce que je propose de construire maintenant

Un outil `tools/partition.py` qui, à partir d'une image de table (ou d'un
fichier de 34 secteurs), affiche la GPT/MBR lisiblement et **produit** une GPT
hybride correcte. Plus un `userland/partition/` qui fait la même chose sur la
tablette et affiche le résultat à l'écran avant toute écriture.
