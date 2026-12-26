#!/usr/bin/env bash
# Compiles one game and lets the machine play it: scripts/essai.sh jeux/loutre-turbo/jeu.c [frames] [-DFLAG]
source "$(dirname "$0")/commun.sh"
src=$(cd "$(dirname "$1")" && pwd)/$(basename "$1"); images=${2:-1200}; option=${3:-}
mkdir -p "$RACINE/.travail"; T=$(mktemp -d "$RACINE/.travail/essai.XXXXXX"); mkdir -p "$T/sd/wiimagine"
# ESSAI_SCRIPT=file.txt replaces the random hands with moves of your own.
[ -n "${ESSAI_SCRIPT:-}" ] && cp "$ESSAI_SCRIPT" "$T/sd/wiimagine/essai.txt" || { echo "bot 3"; echo "frames $images"; for i in 1 2 3 4; do echo "shot $((images * i / 5)) $i"; done; } > "$T/sd/wiimagine/essai.txt"
{ [ -n "$option" ] && echo "#define ${option#-D} 1"; cat "$src"; } > "$T/jeu.c"
docker run --rm --network none --cpus 2 -u "$(id -u):$(id -g)" -v "$RACINE/wii:/wii:ro" -v "$T:/work" -w /wii "$DEVKIT" make -s jeu SRC=/work/jeu.c OUT=/work/jeu
cp "$T/jeu.dol" "$T/sd/wiimagine/essai.dol"
image_essai; chmod -R a+rwX "$T"
docker run --rm --network none --cpus 2 --memory 2g --shm-size 512m --cap-drop ALL --security-opt no-new-privileges -v "$T:/essai" "$ESSAI" || echo "emulator: exit $?"
cat "$T/sortie/wiimagine/rapport.txt" 2>/dev/null || tail -5 "$T/dolphin.log"
echo "$T"
