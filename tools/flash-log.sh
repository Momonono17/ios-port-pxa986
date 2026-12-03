#!/bin/sh
# Lance une image ET garde tout ce que la tablette raconte.
#
#   sh tools/flash-log.sh pe-boot-timers.img
#
# Le fastboot de Google n'affiche rien pendant que le noyau tourne : il attend
# la reponse. Tout ce qui passe par le port serie entre-temps finit donc dans
# le journal -- y compris les lignes "tick", qui sont justement ce qu'on veut
# lire. Le journal est ecrit a cote de l'image, horodate.
set -u

FB="${FASTBOOT:-fastboot}"
IMG="${1:?usage: flash-log.sh <image.img>}"

if [ ! -f "$IMG" ]; then
    echo "pas trouve : $IMG" >&2
    exit 1
fi

LOG="${IMG%.img}-$(date +%Y%m%d-%H%M%S).log"
echo "image   : $IMG"
echo "journal : $LOG"
echo

"$FB" -v boot "$IMG" 2>&1 | tee "$LOG"

echo
echo "--- lignes utiles :"
grep -iE "timer|tick|FATAL|cpu:|gic:|uart|abort" "$LOG" | head -40
echo "--- tout le reste est dans $LOG"
