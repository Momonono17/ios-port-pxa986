# Driver USB *device* sur PXA986 : le plan, et le code qui existe déjà

Objectif : que la tablette se présente comme un appareil USB Apple (VID `0x05AC`)
pour que 3uTools / iTunes la voient. Ce fichier dit ce qu'il faut écrire, où, et
pourquoi c'est faisable.

## 1. Le contrôleur, côté matériel

Le PXA988/PXA986 expose un **OTG DWC2** (Synopsys DesignWare Core 2), aux
adresses de la famille MMP :

| registre | adresse | rôle |
|---|---|---|
| `USB_CTRL` | `0xD4208000` | contrôle global (OTG, PHY, VBUS) |
| `USB_OTG`  | `0xD4208100` | core DWC2 : GOTGCTL, GAHBCFG, GUSBCFG |
| `USB_DEV`  | `0xD4208180` | IN/OUT endpoints, DCFG, DCTL, DIEPCTL |
| `USB_PHY`  | `0xD42081C0` | UTMI+, calibration, VBUS |

**Ces adresses viennent de la famille PXA988 (Linux `arch/arm/mach-mmp/pxa988.c`)
et ne sont PAS encore vérifiées sur la T110.** C'est la première chose à prouver
sur la tablette, avant d'écrire 3000 lignes.

## 2. La pile, côté XNU

Un contrôleur USB *device* dans XNU, c'est la classe `IOUSBDeviceController`
(ou `AppleUSBEHCI` côté host, qui n'a rien à voir). Le chemin :

```
hardware (DWC2)  ->  pxa986_usbd.c   (IOUSBDeviceController)
                       |
                       +-- endpoints 0 (contrôle) / 1-3 (bulk, interrupt)
                       |
                       +-- AppleUSBEthernet / AppleUSBMultitouch
```

## 3. Ce qui existe déjà, et qu'il faut réutiliser

Deux sources à ne PAS réécrire :

1. **Linux `dwc2`** (`drivers/usb/dwc2/`) — la séquence d'init du core, les
   quirks MMP, la gestion des FIFO. C'est la référence pour les valeurs de
   registres, et elle est testée sur cette tablette par le port Linux du même
   auteur (LineageOS 14.1).
2. **`goya_sdcore.inc`** de goya — montre exactement comment ils ont pris un
   driver existant (`sdcore.c` de Windows RT) et l'ont branché dans XNU. Le même
   patron s'applique à l'USB.

## 4. L'ordre des choses, et ce qui bloque

| # | étape | bloquant ? |
|---|---|---|
| 1 | prouver que `0xD4208000` répond sur la tablette | **oui, tout dépend de ça** |
| 2 | init du core DWC2 + endpoint 0 | non |
| 3 | énumération : descripteurs device/config/string | non |
| 4 | `usbmuxd`/`lockdownd` — **fournis par le userland iOS** | non, si iOS boote |
| 5 | `ProductType = iPad2,1` dans le plist | trivial |

**Le point clé** : l'étape 4 vient gratuitement avec un userland iOS. C'est
pourquoi l'USB se fait **après** le boot iOS, pas avant. Écrire le driver USB
maintenant, c'est écrire un pilote que rien n'utilisera tant que `lockdownd` ne
tourne pas.

## 5. Ce que je peux écrire tout de suite, sans la tablette

- la sonde `pxa986_usbd_probe()` : lit les registres DWC2, imprime `GSNPSID`
  (doit valoir `0x4F542xxA` pour un DWC2), la révision, et si le PHY est alimenté.
  **Ça se teste en un boot** et ça valide ou invalide les adresses ci-dessus ;
- le squelette IOKit (`IOUSBDeviceController` sous-classe) avec endpoint 0 ;
- les descripteurs USB Apple (VID/PID, `iPad2,1`).

Le reste dépend du résultat de la sonde.
