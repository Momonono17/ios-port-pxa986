# La base de temps du platform expert

Écrit et **compilé en CI** (`build`, run 47169665195 vert), jamais exécuté sur la
tablette. Les fonctions présentes dans `pe.elf` :
`timer_init`, `timer_now_us`, `timer_start_tick`, `timer_stop_tick`,
`timer_handle_irq`, `timer_tick_count`, `timer_delay_us`.

## Deux horloges, deux métiers

| | A9 global timer | A9 private timer |
|---|---|---|
| usage | **le temps** : monotone, en µs | **le tick** : l'interruption |
| nature | compteur 64 bits libre | rechargeable, prescaler /256 |
| qui | partagé par les 2 cœurs | un par cœur |
| offset | `+0x000` bas, `+0x004` haut | `+0x600` load, `+0x604` counter, `+0x608` ctrl, `+0x60C` status |

Les deux vivent au *private peripheral base* `PXA986_PERIPHBASE`
(`0xFFFEC000` sur un A9 nu — **la valeur du PXA986 reste à vérifier**).

## Ce que le test hôte a attrapé (et qui aurait été invisible sur la tablette)

1. **Le prescaler est un champ, pas un bit.** `(1 << 8)` divise par 1 : un tick
   de 10 ms serait tombé tous les 2,5 ms. Il faut `0xFF << 8`.
2. **Un compteur gelé ≠ un compteur qui compte.** `timer_init()` compare deux
   lectures ; si elles sont égales, l'adresse de base est fausse et
   `timer_now_us()` renvoie **0** plutôt qu'une heure plausible et fausse.
3. **Le bit de statut reste à 1** tant que le timer tourne : compter dessus
   comptait des interruptions fantômes comme des ticks. Un tick n'est
   désormais compté que si le timer est *activé*.
4. **Le PE n'a pas `uint32_t`**, il a `u32` (pas de `<stdint.h>`). Le test hôte
   compile avec `stdint.h` et ne voyait pas l'erreur — d'où un job ARM séparé.

## Valeurs

- `TIMER_FREQ_HZ = 500 MHz` (PERIPHCLK = CPUCLK / 2, CPU 1 GHz). **À mesurer** :
  `timer_delay_us` contre une durée connue, puis corriger la constante.
- tick par défaut : 100 Hz (10 ms), load = `500e6 × 0.01 / 256` = **19531**.

## Ce qui reste

- [ ] Vérifier `PXA986_PERIPHBASE` sur la tablette (premier `timer_now_us()`
      non nul, ou `timer_delay_us(1000000)` ≈ 1 s à la montre).
- [ ] Brancher `timer_handle_irq()` sur `pe_irq_handler` et le GIC
      (le private timer est une PPI : IRQ 29).
- [ ] Mesurer la fréquence réelle.
- [ ] Le ZIP / le recovery : côté Claude, pas ici.
