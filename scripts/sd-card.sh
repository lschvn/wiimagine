#!/usr/bin/env bash
# Builds the Wii app and lays out what goes on the SD card: dist/sd-card/apps/wiimagine
source "$(dirname "$0")/common.sh"
"$ROOT/scripts/kit.sh" lib app
D="$ROOT/dist/sd-card/apps/wiimagine"; rm -rf "$ROOT/dist/sd-card"; mkdir -p "$D"
cp "$ROOT/wii/build/wiimagine.dol" "$D/boot.dol"
cp "$ROOT/wii/card/meta.xml" "$ROOT/wii/card/icon.png" "$D/"
cp -R "$ROOT/wii/build/data" "$D/data"
echo "Copy what is in dist/sd-card to the root of the SD card ($(du -sh "$ROOT/dist/sd-card" | cut -f1 | tr -d ' '))."
