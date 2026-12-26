# Shared by the other scripts: the two containers, always without a network and with few rights.
set -euo pipefail
RACINE=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
DEVKIT=devkitpro/devkitppc@sha256:04bab308c032848c1ca5a09c02b4aaa4d505efd7996aab05b9a4eb15231b2868
# Named after what it is made from, as in server/src/containers.ts: a change builds another one.
ESSAI=wiimagine-essai:$(cat "$RACINE/docker/essai.Dockerfile" "$RACINE/docker/essai.sh" | shasum | cut -c1-10)
wii() { docker run --rm --network none --cpus "${WIIMAGINE_CPUS:-2}" -u "$(id -u):$(id -g)" -v "$RACINE/wii:/wii" -w /wii "$DEVKIT" make -s "$@"; }
image_essai() { docker image inspect "$ESSAI" >/dev/null 2>&1 || docker build -q -t "$ESSAI" -f "$RACINE/docker/essai.Dockerfile" "$RACINE/docker"; }
