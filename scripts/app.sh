#!/usr/bin/env bash
# Runs the Wii app in the emulator with a script of what the player does:
#   scripts/app.sh script.txt [folder copied over the SD card]
# ESSAI_RESEAU: a container whose network it shares (a running server), nothing otherwise.
source "$(dirname "$0")/commun.sh"
mkdir -p "$RACINE/.travail"; T=$(mktemp -d "$RACINE/.travail/app.XXXXXX")
mkdir -p "$T/sd/apps/wiimagine" "$T/sd/wiimagine"
cp -R "$RACINE/wii/build/data" "$T/sd/apps/wiimagine/data"
cp "$RACINE/wii/build/wiimagine.dol" "$T/jeu.dol"
cp "$RACINE/wii/build/wiimagine.dol" "$T/sd/apps/wiimagine/boot.dol"
[ -n "${2:-}" ] && cp -R "$2/." "$T/sd/"
cp "$1" "$T/sd/wiimagine/app.txt"
image_essai; chmod -R a+rwX "$T"
docker run --rm --network "${ESSAI_RESEAU:-none}" --cpus 2 --memory 2g --shm-size 512m --cap-drop ALL --security-opt no-new-privileges \
  -e ESSAI_SECONDES="${ESSAI_SECONDES:-40}" -e ESSAI_VITESSE="${ESSAI_VITESSE:-0}" -e ESSAI_SD="${ESSAI_SD:-128M}" -v "$T:/essai" "$ESSAI" || echo "emulator: exit $?"
cat "$T/sortie/wiimagine/rapport.txt" 2>/dev/null || tail -5 "$T/dolphin.log"
echo "$T"
