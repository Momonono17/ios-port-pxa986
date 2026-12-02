# GPIO, I2C et touch (BT532)

Trois petits drivers qui vont ensemble : le touch a besoin de l'I2C (pour ses
registres) et du GPIO (pour sa ligne d'interruption), et le rétroéclairage
(VX5B3D) a besoin de l'I2C aussi.

Statut : **écrits, testés sur hôte, jamais compilés contre XNU, jamais lancés
sur la tablette.**

| Fichier | Rôle |
|---------|------|
| `gpio/pxa986_gpio.c` | mux (alternate function), direction, niveau, détection de front |
| `i2c/pxa986_i2c.c` | maître CI2C polled : écriture/lecture de registres, NAK et erreur de bus signalés |
| `touch/bt532.c` | protocole BT532 : version, rapport de points, acquittement d'interruption |
| `gpio/tests/pxa986_input_test.c` | test hôte des trois, avec registres et bus factices |

## Adresses et câblage (kernel T110, non vérifiés sur la tablette)

- I2C0 `0xD4011000`, I2C1 `0xD4010800`, I2C2 `0xD4037000`
- Touch : BT532 sur **I2C1, adresse 0x20**, SCL **GPIO87**, SDA **GPIO88**,
  interruption **GPIO94**
- GPIO : GPLR `+0x00`, GPDR `+0x0C`, GPSR `+0x18`, GPCR `+0x24`, GRER `+0x30`,
  GFER `+0x3C`, GEDR `+0x48` (écrire 1 pour effacer), GAFR `+0x54`

## Ce qui reste à confirmer sur la tablette

1. **Les pins sont-ils muxés ?** GPIO87/88 en fonction 1 (I2C1) et GPIO94 en
   entrée : le bootloader le fait peut-être déjà. À lire au démarrage.
2. **Polarité de l'interruption du touch** (front descendant ou les deux) et
   si elle est active à l'état bas.
3. **Résolution du panneau tactile** : `max_x`/`max_y` sont à 800×480 par
   défaut dans `bt532.c` ; il faut les lire du contrôleur.
4. **Chargement du firmware BT532** : le driver T110 envoie un firmware au
   démarrage. Ce n'est pas implémenté ici ; si le contrôleur démarre sans, le
   protocole de base suffit pour tester.

## Test hôte

    cd drivers/xnu
    cc -DPXA986_GPIO_HOST -DPXA986_I2C_HOST \
       gpio/tests/pxa986_input_test.c -o t && ./t

(le test inclut lui-même les trois drivers : les passer aussi sur la ligne de
commande les définirait deux fois)

Couvre : le packing des alternate functions, direction et niveau des pins, la
détection de front et son effacement, la séparation des banques au-delà du
pin 63 ; l'init I2C et l'adresse dans ISAR, une écriture registre+données, une
lecture registre puis octets, le NAK et l'erreur de bus ; la version BT532, le
passage en mode actif, un rapport à un point décodé en x/y, un lever de doigt,
et l'acquittement d'interruption.
