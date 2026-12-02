# Écran : ce que le noyau fait maintenant, et ce qui manque

Le noyau active le LCD et le DSI au démarrage et dessine des barres de
couleur. **Attends-toi quand même à un écran noir** : il reste une pièce que
le noyau ne fait pas encore.

## Ce qui est fait (`pe-pxa986/drivers/lcd.c`)

| Étape | Ce qui est écrit | Si ça échoue |
|-------|------------------|--------------|
| sonde | lecture de `PITCH` et `DSI_CTRL` | `lcd: no answer at 0xD420B000` |
| framebuffer | adresse `0x11000000`, pitch 1600, 800×480, RGB565 | `pitch did not stick` |
| timing | porches, largeurs de synchro, horloge pixel 33.2 MHz | — |
| DSI | 2 lanes, mode vidéo, porches | — |
| dessin | remplissage noir puis 8 barres de couleur | — |
| activation | `GRA_ENA` en dernier | — |

Le log série doit afficher :

    lcd: up, 800x480, framebuffer @11000000 pitch 1600
    lcd: colour bars drawn

## Ce qui manque encore, dans l'ordre

1. **Le pont VX5B3D** (Quicklogic MIPI → LVDS). C'est lui qui alimente le
   panneau, et il se programme **en I2C** avant la première image. Sans lui :
   noir, même si tout le reste est correct. Il faut la séquence du noyau T110
   (`Lcd_mipi2lvds_vx5b3d.c`), donc le driver I2C côté noyau d'abord.
2. **Le rétroéclairage** : souvent un GPIO ou un registre du PMIC, à trouver
   dans le noyau T110. Un panneau alimenté mais sans rétroéclairage reste noir
   en apparence.
3. **Les vrais timings du panneau** : `board-goya-display.c` du noyau T110 les
   donne. Ceux du noyau sont des valeurs typiques, marquées comme telles.
4. **Les horloges** : si le LCD n'est pas horlogé par l'APMU au moment où on
   écrit, `lcd_init()` renvoie -1. Dans ce cas il faut activer l'horloge LCD
   dans `pe-pxa986/drivers/` (APMU, registre à confirmer).

## Comment savoir où ça bloque

Sur le port série, une seule ligne suffit :

- `lcd: no answer` → bloc pas horlogé, ou mauvaise adresse.
- `lcd: pitch did not stick` → le contrôleur répond mais ignore les écritures
  (horloge partielle, ou mauvais décalage de registre).
- `lcd: up, ... colour bars drawn` mais écran noir → le noyau a fait sa part :
  c'est le pont VX5B3D et/ou le rétroéclairage.
