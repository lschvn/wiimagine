#!/usr/bin/env bash
# The whole way, on a Mac with Docker Desktop: the Wii app in the emulator, talking to the PC side running here.
#   WIIMAGINE_AGENT=demo WIIMAGINE_PORT=8014 npm start        (in another terminal)
#   scripts/chaine.sh script.txt [folder copied over the SD card]
# IDEE="..." answers the phone page a few seconds after the QR code shows up.
source "$(dirname "$0")/commun.sh"
id=$(curl -sf http://localhost:8014/pc/id) || { echo "The PC side is not running on port 8014."; exit 1; }
nom=wiimagine-relais-$$
docker run -d --rm --name "$nom" --cap-drop ALL --memory 256m -e ID="$id" -e IDEE="${IDEE:-}" -v "$RACINE/scripts/relais.mjs:/r.mjs:ro" node:22-alpine node /r.mjs > /dev/null
trap 'docker logs "$nom" 2>&1 | tail -${LIGNES:-30}; docker kill "$nom" > /dev/null' EXIT
ESSAI_RESEAU="container:$nom" ESSAI_VITESSE=${ESSAI_VITESSE:-1} ESSAI_SECONDES=${ESSAI_SECONDES:-60} "$RACINE/scripts/app.sh" "$@"
