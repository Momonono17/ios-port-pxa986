# Noyau Darwin 15 (xnu-3248) pour le PXA988

## Constat (mesuré le 2026-12-09)
- xnu-3248.60.10 public = x86 seulement : pas de `osfmk/arm`, pas de `osfmk/arm64`.
- xnu-hd2 (nos sources) = base Darwin 13 + couche ARM. Presque tous les fichiers indépendants de la machine
  diffèrent d'xnu-3248 (osfmk/kern 114/131, osfmk/mach 130, bsd/kern 91/91, bsd/sys 240/253, bsd/net 147/152, libkern 174/166).
- Donc « noyau 15 » = greffer notre couche ARM (osfmk/arm, bsd/dev/arm, pexpert/arm, pilotes IOKit PXA988) sur xnu-3248.

## Étapes
1. `tools/xnu15/fetch.sh` : récupère xnu-3248 à côté de xnu-hd2.
2. Faire compiler xnu-3248 SANS ARM en x86 (Linux) pour valider la chaîne de build (cctools/ld64 déjà là).
3. Importer osfmk/arm + machine headers : adapter à l'API MI de 3248 (pmap, thread, trap, cpu data, sched, kdp).
4. Portage de bsd/dev/arm (unix_syscalls, signaux, machdep) vers la table de syscalls 3248.
5. Pilotes PXA988 (SDHC, touch, display, timers, GIC) en IOKit 3248.
6. Démarrage sur la tablette avec le chargeur actuel (boot_args/device tree identiques).

## En attendant (utile aux deux voies)
Chaque appel refusé à launchd (`goya_sctrace`) montre l'interface Darwin 15 qui manque : on la réutilise telle quelle.

## Décision (2026-12-09) : ARM directement, pas de détour x86
`tools/xnu15/graft.sh <hd2/xnu patché> <xnu-3248> <sortie>` copie la couche ARM (osfmk/arm, pexpert/arm, bsd/dev/arm,
pilotes IOKit ARM, en-têtes machine/) dans une copie d'xnu-3248. Premier passage (arbre 56 Mo) : la liste des fichiers
d'xnu-3248 qui ne connaissent que i386/x86_64 est dans `notes/kernel15-graft-todo.txt` (42 fichiers) : c'est la file de travail
pour ajouter la branche ARM. Rien ne compile encore : l'étape suivante est de lancer le build ARM et de corriger les erreurs en boucle.
