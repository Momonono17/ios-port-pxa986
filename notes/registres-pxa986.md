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

## Adresses extraites du noyau T110 (T110-android/android_kernel_samsung_goya, commit 3c50b45)

Source : arch/arm/mach-mmp/pxa988.c et include/. Le noyau gere explicitement PXA986 en plus de PXA988 (cpu_is_pxa986() dans acpuclock-pxa988.c), donc ces adresses sont probablement communes. A VERIFIER sur la tablette avant tout usage.

- Base APB : 0xd4000000 (taille 0x200000)
- UART0 : 0xd4036000 (IRQ 4/5), UART1 : 0xd4017000 (IRQ 21/22), UART2 : 0xd4018000 (IRQ 23/24)
- I2C0 : 0xd4011000, I2C1 : 0xd4010800, I2C2 : 0xd4037000
- Clavier : 0xd4012000
- PMU APMU : 0xd4282800
- USB device (UDC) : 0xd4208000 (registres), 0xd4207000 (PHY)

Pas encore trouve :
- Controleur d'interruptions : le noyau utilise "mrvl,mmp-intc" / "mrvl,mmp2-intc" (fichier irq.c), adresse a extraire du device tree ou de irq.c
- Timers : fichier regs-timers.h a lire
- Affichage et MMC : a chercher dans les fichiers de board (board-*.c)
