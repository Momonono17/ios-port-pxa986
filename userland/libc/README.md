# Libc d'Apple, compilée pour armv7

`apple-oss-distributions/Libc` est public et compile pour armv7 (Apple le
faisait jusqu'à iOS 10). Ce qui manque, ce n'est pas la Libc : c'est **ce
qu'elle appelle**.

## Ce que la Libc attend du noyau

| Couche | Ce qu'il faut fournir | Notre état |
|--------|----------------------|------------|
| syscalls | `SYS_open`, `read`, `write`, `mmap`, `exit`… | **rien** |
| TLS | `_pthread_set_self`, registre `TPIDRURW` | rien |
| allocation | `mmap`/`brk` pour `malloc` | rien |
| temps | `gettimeofday`, `mach_absolute_time` | timer PXA986 écrit |
| sortie | `write(1, …)` → framebuffer ou UART | framebuffer acquis |

La première brique utile n'est donc pas la Libc : c'est **`write`**. Tant que
`write(1, "x", 1)` ne fait rien, la Libc ne peut pas même dire bonjour.

## L'ordre

1. **`write` sur le framebuffer** (police 5×7, comme `hello/`) — c'est le
   `printf` du système. Fait dans `userland/libc/console.c`.
2. **`exit`** — arrêter proprement, ou boucler.
3. **`mmap`/`brk`** — un bump allocator sur une plage mémoire réservée.
4. **TLS + `pthread` minimal** — `TPIDRURW` est un registre du Cortex-A9, pas
   une structure : c'est le plus simple des trois.
5. **Alors seulement**, compiler la Libc d'Apple contre ces primitives.

## Ce qu'on n'aura pas

`UIKit`, `SpringBoard`, `CoreFoundation` en partie : non publics. Le plafond
reste un système Darwin, pas l'écran d'accueil d'iPad.
