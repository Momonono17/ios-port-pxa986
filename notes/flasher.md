# Flasher l'image sur la tablette (T110)

L'artefact `pe-pxa986-<sha>` du workflow GitHub contient `pe.bin` et
`boot.img`. C'est `boot.img` qui s'installe.

## Avant de flasher

1. **Sauvegarde la partition boot d'origine** : dans TWRP,
   Backup → cocher *Boot* → Swipe. Sans ça, pas de retour en arrière.
2. Vérifie que c'est bien le modèle **SM-T110** (Tab 3 Lite 7.0, PXA986).
   Sur un autre SoC (T113, etc.), l'image ne fera rien de bon.

## Par TWRP (le plus simple, pas de PC)

1. Copie `boot.img` sur la carte SD ou la mémoire interne.
2. TWRP → Install → *Install Image* (bouton en bas à droite) → choisis
   `boot.img` → sélectionne la partition **Boot** → Swipe.
3. Redémarre. Écran noir attendu : le noyau n'a pas encore d'affichage.

## Par fastboot / Odin (si TWRP n'est pas là)

- fastboot : `fastboot flash boot boot.img`
- Odin : mettre `boot.img` dans la case *AP* — **attention**, Odin attend
  normalement un `.tar`, donc `tar -cf boot.tar boot.img` d'abord.

## Ce que tu dois voir après le flash

Rien à l'écran (pas de framebuffer encore), et **sur le port série**
(115200 8N1, à confirmer) :

    PXA986 platform expert
    console: uart @... baud 57600 ...
    cpu: id=... periphbase=...
    probe: LCD[..]=.. SDH0[40]=.. ...

Si l'écran reste noir **et** que le port série ne dit rien, c'est le
bootloader qui n'a pas démarré le noyau : à vérifier dans cet ordre —
adresse de chargement (`0x10008000`), taille du kernel dans l'en-tête, et
`cmdline`.

## Revenir en arrière

TWRP → Restore → la sauvegarde *Boot* faite à l'étape 1.
