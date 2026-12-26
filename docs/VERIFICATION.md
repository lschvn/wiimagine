# What was checked, and how

Last run: 26 December 2026, on an Apple Silicon Mac with Docker Desktop and Node 26. "The emulator" is Dolphin
from Debian, without a screen, in the container of `docker/player.Dockerfile`.

| What | How | Result |
| --- | --- | --- |
| Pairing, state, library, QR codes, texture and music changes, filters | `npm test` | 10 of 10 |
| The making of a game with a clumsy writer: a program that does not compile, one that crashes, one that works | `npm run test:workshop` | the error and the line of the crash go back to the writer, the third version is kept |
| QR codes | read back with the decoder built into macOS | 4 of 4 |
| Every screen of the app | photographed in the emulator, compared by eye with the design | same layout, colours and words |
| Pairing, phone, creation, library, cover | `scripts/full-run.sh`: the app in the emulator, talking to the real PC side, with the `demo` writer | from the idea to "Your game is ready!" without a hand on it |
| Playing a game from the app, then coming back | same | back on the home screen, score kept |
| A game that crashes, started from the app | same | "Oops" screen with the last event and the time, then a repaired version 2 |
| Turbo Otter, one minute of random play | `scripts/try.sh games/turbo-otter/game.c 3600` | no crash, steady memory |
| Disc changes | on a made-up disc image holding one texture and one tune | right files in the patch |

## Not checked

- **A real Wii.** Everything above ran in an emulator. Expect surprises with Wi-Fi, SD cards, the Wiimote's
  pointer and tilt, the timing of a real GPU, and old TVs.
- **Hermes Agent writing a whole game.** The Mac used here had Hermes installed but no model chosen. What was
  checked is everything around it, with other writers in its place. The questions it gets are in
  `server/src/prompts.ts`; they will need tuning.
- **Riivolution loading a patch**, and disc changes on a commercial game.
- A PC under Windows or Linux.
