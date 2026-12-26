#!/usr/bin/env bash
# Builds the game kit, then the Wii app: scripts/kit.sh [lib|app]
source "$(dirname "$0")/common.sh"
[ -f "$ROOT/wii/build/gen/screens.h" ] || node "$ROOT/tools/pack.mjs"
wii -j2 "${@:-lib}"
