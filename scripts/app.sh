#!/usr/bin/env bash
# Runs the Wii app in the emulator with a script of what the player does:
#   scripts/app.sh script.txt [folder copied over the SD card]
# PLAY_NETWORK: a container whose network it shares (a running server), nothing otherwise.
source "$(dirname "$0")/common.sh"
mkdir -p "$ROOT/.work"; T=$(mktemp -d "$ROOT/.work/app.XXXXXX")
mkdir -p "$T/sd/apps/wiimagine" "$T/sd/wiimagine"
cp -R "$ROOT/wii/build/data" "$T/sd/apps/wiimagine/data"
cp "$ROOT/wii/build/wiimagine.dol" "$T/game.dol"
cp "$ROOT/wii/build/wiimagine.dol" "$T/sd/apps/wiimagine/boot.dol"
[ -n "${2:-}" ] && cp -R "$2/." "$T/sd/"
cp "$1" "$T/sd/wiimagine/app.txt"
player_image; chmod -R a+rwX "$T"
docker run --rm --network "${PLAY_NETWORK:-none}" --cpus 2 --memory 2g --shm-size 512m --cap-drop ALL --security-opt no-new-privileges \
  -e PLAY_SECONDS="${PLAY_SECONDS:-40}" -e PLAY_SPEED="${PLAY_SPEED:-0}" -e PLAY_SD="${PLAY_SD:-128M}" -v "$T:/play" "$PLAYER" || echo "emulator: exit $?"
cat "$T/out/wiimagine/report.txt" 2>/dev/null || tail -5 "$T/dolphin.log"
echo "$T"
