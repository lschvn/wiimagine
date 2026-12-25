#!/usr/bin/env bash
# Builds the game kit, then the Wii app: scripts/kit.sh [lib|app]
source "$(dirname "$0")/commun.sh"
[ -f "$RACINE/wii/build/gen/ecrans.h" ] || node "$RACINE/tools/pack.mjs"
wii -j2 "${@:-lib}"
