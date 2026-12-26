#!/usr/bin/env bash
# Builds the Wii app and lays out what goes on the SD card: dist/carte-sd/apps/wiimagine
source "$(dirname "$0")/commun.sh"
"$RACINE/scripts/kit.sh" lib app
D="$RACINE/dist/carte-sd/apps/wiimagine"; rm -rf "$RACINE/dist/carte-sd"; mkdir -p "$D"
cp "$RACINE/wii/build/wiimagine.dol" "$D/boot.dol"
cp "$RACINE/wii/carte/meta.xml" "$RACINE/wii/carte/icon.png" "$D/"
cp -R "$RACINE/wii/build/data" "$D/data"
echo "Copy what is in dist/carte-sd to the root of the SD card ($(du -sh "$RACINE/dist/carte-sd" | cut -f1 | tr -d ' '))."
