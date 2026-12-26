#!/usr/bin/env bash
# Compiles one game and lets the machine play it: scripts/try.sh games/turbo-otter/game.c [frames] [-DFLAG]
source "$(dirname "$0")/common.sh"
src=$(cd "$(dirname "$1")" && pwd)/$(basename "$1"); frames=${2:-1200}; option=${3:-}
mkdir -p "$ROOT/.work"; T=$(mktemp -d "$ROOT/.work/try.XXXXXX"); mkdir -p "$T/sd/wiimagine"
# PLAY_SCRIPT=file.txt replaces the random hands with moves of your own.
[ -n "${PLAY_SCRIPT:-}" ] && cp "$PLAY_SCRIPT" "$T/sd/wiimagine/trial.txt" || { echo "bot 3"; echo "frames $frames"; for i in 1 2 3 4; do echo "shot $((frames * i / 5)) $i"; done; } > "$T/sd/wiimagine/trial.txt"
{ [ -n "$option" ] && echo "#define ${option#-D} 1"; cat "$src"; } > "$T/game.c"
docker run --rm --network none --cpus 2 -u "$(id -u):$(id -g)" -v "$ROOT/wii:/wii:ro" -v "$T:/work" -w /wii "$DEVKIT" make -s game SRC=/work/game.c OUT=/work/game
cp "$T/game.dol" "$T/sd/wiimagine/trial.dol"
player_image; chmod -R a+rwX "$T"
docker run --rm --network none --cpus 2 --memory 2g --shm-size 512m --cap-drop ALL --security-opt no-new-privileges -v "$T:/play" "$PLAYER" || echo "emulator: exit $?"
cat "$T/out/wiimagine/report.txt" 2>/dev/null || tail -5 "$T/dolphin.log"
echo "$T"
