# Installer iOS 6.1.3 sur la carte microSD de la T110, depuis Windows

Tu branches la carte sur ton PC, tu écris, tu la remets dans la tablette. Rien
d'autre. Ce fichier donne les commandes exactes, dans l'ordre.

## Ce que tu dois avoir

| quoi | où le prendre |
|---|---|
| l'IPSW iPad 2 iOS 6.1.3 (10B329) | ipsw.me → iPad2,1 → 6.1.3 (≈ 900 Mo) |
| la clé vfdecrypt du root DMG | theiphonewiki.com ou `api.ipsw.me/v4/keys/ipsw/iPad2,1/10B329` |
| **balenaEtcher** | balena.io/etcher — gratuit, un .exe, pas d'installation |

Et c'est tout. **Pas besoin de WSL, pas besoin de dmg.exe, pas besoin de Linux.**

## Étape 1 — préparer le root filesystem (une seule fois)

Le root iOS doit être décrypté et mis à la bonne taille. Ça se fait **en CI
Linux** (gratuit, automatique) :

```
gh workflow run prepare-ios-root.yml \
  -f ipsw_url=<lien de l'IPSW> -f dmg=048-2634-005.dmg -f key=<clé>
```

> ⚠️ Ne mets pas un IPSW Apple en clair dans un dépôt public : le workflow prend
> une URL que **toi** tu contrôles, et l'artefact reste privé dans ton compte
> GitHub Actions. Si tu préfères ne rien télécharger chez GitHub, fais-le une
> fois sur un Linux (VM, ou le PC d'un ami) avec `prepare-rootfs.sh`.

Tu télécharges `root.hfs` depuis l'onglet **Actions → artefacts**.

## Étape 2 — écrire la carte

1. Branche la carte microSD sur le PC (lecteur de carte ou adaptateur SD).
2. Ouvre **balenaEtcher**.
3. `Flash from file` → ton `root.hfs`.
4. `Select target` → **la carte uniquement**. Vérifie la lettre et la taille :
   si Etcher propose un disque de 500 Go, c'est ton disque système, décoche-le.
5. `Flash!` — il écrit, vérifie, et te dit « Flash Complete ».

Etcher écrit **à partir du début de la carte** : la partition 1 (firmware) est
remplacée. Sur cette tablette c'est acceptable : le firmware vit en eMMC, pas
sur la carte.

## Étape 3 — remettre la carte et démarrer

1. Carte dans la tablette, tablette en **TWRP** ou en **U-Boot**.
2. Le noyau doit être lancé avec `rd=disk0s2` dans les boot-args.
3. Sur la console : `login:` — c'est iOS 6 qui a démarré.

## Si ça ne démarre pas

| symptôme | cause probable |
|---|---|
| rien à l'écran | le noyau n'est pas celui de goya (le nôtre ne monte pas encore HFS+) |
| `panic: no root device` | `rd=disk0s2` absent, ou la carte n'est pas vue (driver SDHCI) |
| `login:` mais clavier absent | normal : le tactile et le clavier arrivent après |

## Ce qui manque encore, et qui n'est pas dans ce dépôt

Le **noyau**. Celui de goya boote iOS 6 ; le nôtre (`pe-pxa986/`) est un platform
expert, pas encore un XNU complet. Tant que le patch PXA988 de goya n'est pas
porté ici, la carte sera prête mais la tablette ne lira rien.
