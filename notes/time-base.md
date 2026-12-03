# La base de temps du platform expert

Écrite, **compilée et liée en CI** (run `47181764375` vert), **jamais exécutée
sur la tablette**. Adresses dans `pe.elf` (chargé à `0x10008000`) :

| symbole | adresse | taille |
|---|---|---|
| `timer_init` | `0x10008efc` | 168 o |
| `timer_now_us` | `0x10008fa4` | 52 o |
| `timer_start_tick` | `0x10008fd8` | 96 o |
| `timer_stop_tick` | `0x10009038` | 24 o |
| `timer_handle_irq` | `0x10009050` | 72 o |
| `timer_tick_count` | `0x10009098` | 16 o |
| `timer_delay_us` | `0x100090a8` | 132 o |
| `pe_irq_handler` | `0x1000912c` | 220 o |

## Deux horloges, deux métiers

| | A9 global timer | A9 private timer |
|---|---|---|
| usage | **le temps** : monotone, en µs | **le tick** : l'interruption |
| nature | compteur 64 bits libre | rechargeable, prescaler /256 |
| qui | partagé par les 2 cœurs | un par cœur |
| offsets | `+0x000` bas, `+0x004` haut | `+0x600` load, `+0x604` counter, `+0x608` ctrl, `+0x60C` status |

Les deux vivent au *private peripheral base* lu par `cpu_read_periphbase()`
(CP15 c15) — **la vraie valeur sur le PXA986 est celle que le noyau loguera**.

## Le tick tourne pour de vrai

`pe_irq_handler` reconnaît l'IRQ 29 (PPI du private timer), appelle
`timer_handle_irq()`, qui efface son propre statut et incrémente le compteur.
Le PE imprime **tous les 100 ticks** :

```
timer: t0=0 us
timer: tick 10 ms, load 5000000
timer: 1 ms took N us, 10 ms took M us
PE bring-up done, ticking
tick 100  t=1000213 us
tick 200  t=2000407 us
...
```

C'est ce qui distingue **un noyau vivant d'un noyau figé** sur une tablette
sans console : si la dernière ligne `tick` avance, le temps tourne.

## La fréquence se mesure elle-même

`TIMER_FREQ_HZ = 500 MHz` (PERIPHCLK = CPUCLK / 2, CPU 1 GHz) est une
**hypothèse**. Le bring-up chronomètre donc une attente de 1 ms et une de 10 ms
et imprime les deux : si elles ne sont pas dans un rapport **1:10**, la
constante est fausse et le log le dit. Corriger `TIMER_FREQ_HZ` en conséquence.

## Ce que le test hôte a attrapé (invisible sur la tablette)

1. **Le prescaler est un champ, pas un bit.** `(1 << 8)` divise par 1 : un tick
   de 10 ms serait tombé tous les 2,5 ms. Il faut `0xFF << 8`.
2. **Un compteur gelé ≠ un compteur qui compte.** `timer_init()` compare deux
   lectures ; si elles sont égales, l'adresse de base est fausse et
   `timer_now_us()` renvoie **0** plutôt qu'une heure plausible et fausse.
3. **Le bit de statut reste à 1** tant que le timer tourne : compter dessus
   comptait des interruptions fantômes comme des ticks. Un tick n'est compté
   que si le timer est *activé*.
4. **Le PE n'a pas `uint32_t`**, il a `u32` (pas de `<stdint.h>`). Le test hôte
   compile avec `stdint.h` et ne voyait pas l'erreur — d'où le job ARM.

## Ce qui reste

- [ ] Lancer `boot.img` sur la tablette et lire `timer: 1 ms took … / 10 ms took …`
      → corriger `TIMER_FREQ_HZ` si le rapport n'est pas 1:10.
- [ ] Confirmer que les lignes `tick` avancent (noyau vivant).
- [ ] Brancher la même base de temps sur le scheduling XNU (`ml_` clock).
- [ ] Le ZIP / le recovery : côté Claude, pas ici.
