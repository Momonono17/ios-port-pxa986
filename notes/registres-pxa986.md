# Registres PXA986 (a completer)

Source a utiliser : documentation publique du SoC et sources Linux/Android du T110, sans dependre de pilotes Apple.

- [ ] Controleur d'interruptions : adresse, format
- [ ] Timers : adresse, frequence
- [ ] UART (debug) : adresse, baudrate
- [ ] Affichage : controleur, framebuffer
- [ ] Stockage : eMMC/SD
- [ ] WiFi : SD8777 sur SDIO

## Etat de la documentation (recherche du 2 decembre 2026)

- Aucune datasheet publique du PXA986 trouvee. Une fiche generaliste (devicebeast) confirme le SoC et la tablette T110/T111, sans registres.
- Le CPU est un Cortex-A9 : le controleur d'interruptions et les timers prives suivent la documentation publique ARM (GIC / Cortex-A9 MPCore, ARM DDI 0407). C'est une base solide pour la partie CPU.
- Les blocs propres a Marvell (UART, timers SoC, affichage, MMC) ne sont pas documentes publiquement pour le PXA986. Les docs PXA3xx (Toradex) et PXA168/MMP2 (noyau Linux) sont pour d'autres puces : a ne pas prendre comme reference directe.
- Source la plus utile a exploiter : le noyau du T110 (organisation T110-android), qui contient les adresses reelles utilisees par le SoC.
