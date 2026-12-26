#!/usr/bin/env bash
# The whole way, on a Mac with Docker Desktop: the Wii app in the emulator, talking to the PC side running here.
#   WIIMAGINE_AGENT=demo WIIMAGINE_PORT=8014 npm start        (in another terminal)
#   scripts/full-run.sh script.txt [folder copied over the SD card]
# IDEA="..." answers the phone page a few seconds after the QR code shows up.
source "$(dirname "$0")/common.sh"
id=$(curl -sf http://localhost:8014/pc/id) || { echo "The PC side is not running on port 8014."; exit 1; }
name=wiimagine-relay-$$
docker run -d --rm --name "$name" --cap-drop ALL --memory 256m -e ID="$id" -e IDEA="${IDEA:-}" -v "$ROOT/scripts/relay.mjs:/r.mjs:ro" node:22-alpine node /r.mjs > /dev/null
trap 'docker logs "$name" 2>&1 | tail -${LOG_LINES:-30}; docker kill "$name" > /dev/null' EXIT
PLAY_NETWORK="container:$name" PLAY_SPEED=${PLAY_SPEED:-1} PLAY_SECONDS=${PLAY_SECONDS:-60} "$ROOT/scripts/app.sh" "$@"
