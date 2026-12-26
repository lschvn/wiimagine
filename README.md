<p align="center"><img src="design/art/logo.svg" width="420" alt="Wiimagine"></p>

<p align="center">Tell your Wii about a game. Blow on the dandelion. Play it.</p>

<p align="center">
  <img src="docs/images/accueil.png" width="49%" alt="Home screen of the Wii app: start from a blank page, start from a game, my games">
  <img src="docs/images/creation.png" width="49%" alt="A dandelion losing its seeds at night while the game goes through five steps">
  <img src="docs/images/pret.png" width="49%" alt="Your game is ready: the box of Loutre Turbo and a Play button">
  <img src="docs/images/loutre-turbo.png" width="49%" alt="Loutre Turbo: an otter in a floating kart races down a river towards a gate">
</p>

Wiimagine is a homebrew app for the Wii, in French, and a small program for your computer. You choose a kind of
game and a mood, say your idea on the TV or on your phone, and blow (or hold A). On the computer,
[Hermes Agent](https://github.com/NousResearch/hermes-agent) writes the game in C. The computer compiles it, lets
an emulator play it for a minute, sends every error or crash back to be fixed, then puts the game on your Wii with
its box. If a game stops one day, the Wii says what was happening and asks for a repaired version.

> **Young project.** The whole way runs in the Dolphin emulator. It has not been tried on a real Wii yet, and
> Hermes has not written a full game through it yet. [What was checked, and what was not](docs/VERIFICATION.md).

## Try it

You need [Docker](https://docs.docker.com/get-docker/), [Node](https://nodejs.org) 22.18 or later, and for the real
thing a Wii with the [Homebrew Channel](https://wii.hacks.guide), an SD card and
[Hermes Agent](https://github.com/NousResearch/hermes-agent) with a model chosen (`hermes setup`).

**On the computer**

```bash
git clone https://github.com/lschvn/wiimagine.git && cd wiimagine && npm start
```

Nothing to install: there are no npm packages. The first start downloads the Wii tools and builds the player, which
takes a few minutes. Then open the address it prints. To look around without any AI, start it with
`WIIMAGINE_AGENT=demo npm start`: every idea gives the sample game.

**On the Wii**

```bash
scripts/carte-sd.sh
```

Copy what is in `dist/carte-sd` to the root of the SD card and open Wiimagine from the Homebrew Channel. The first
time, the TV shows four digits: type them on the page of the computer. Both must be on the same network.

## Writing games

A game is one C file that only knows [`wiimagine.h`](wii/lib/wiimagine.h): shapes, sprites made of letters, text,
simple lit 3D, pads, sounds, tunes written as notes, and a few saved numbers. HOME, crashes and frozen loops are
handled underneath. [Loutre Turbo](jeux/loutre-turbo/jeu.c) is a complete one, and the example Hermes gets.

```bash
scripts/essai.sh jeux/loutre-turbo/jeu.c
```

This compiles a game, plays it with random hands and leaves a report and pictures. Your own games can be written by
hand this way.

| Setting | |
| --- | --- |
| `WIIMAGINE_AGENT` | `hermes` (default), `commande`, or `demo` |
| `WIIMAGINE_COMMANDE` | with `commande`: any program that reads a question on its input and prints the answer |
| `WIIMAGINE_MODELE`, `WIIMAGINE_REFLEXION` | the model and effort passed to Hermes |
| `WIIMAGINE_REGARD=0` | skips the step where Hermes looks at a picture of the game |
| `WIIMAGINE_DOSSIER` | where games are kept, `~/Wiimagine` by default |
| `WIIMAGINE_PORT` | 80, or 8014 when it is taken |
| `WIIMAGINE_CPUS` | cores for the containers, 2 by default |

## Changing a game you own

Experimental. Point the computer's page at the folder of your own disc copies (ISO, WBFS, RVZ). Wiimagine reads
them, never changes them, and sends the Wii only the changed files, as a patch for
[Riivolution](https://aerialx.github.io/rvlution.net/) to use with your disc. It can turn the colours of textures and
the pace of music in games that keep them in ordinary files. Speed, gravity and courses live inside each game's
program and need a profile in `server/profils`. None is included yet.

## Safety

- **Ideas are only text.** Hermes gets them with no tool to reach your files or run a command.
- **Games run in containers on the computer**, with no network, no rights and limits on memory and time.
- **On the Wii there is no such wall.** Programs may only call the kit and plain calculation, which stops mistakes,
  not someone determined.
- **Your home network is trusted.** Requests carry a key, but nothing is encrypted. Someone who listens at the very
  moment of pairing can try all ten thousand codes and learn that key. Pair at home, not at a convention.
- The page of the computer only answers to that computer.

## Inside

| | |
| --- | --- |
| `wii/source` | the app: screens, network, library |
| `wii/lib` | the game kit, and the 256 bytes that bring you back to Wiimagine after a game |
| `server` | the PC side: pairing, the workshop, the phone's page |
| `design` | the screens as HTML, photographed for the Wii by `tools/bake.mjs` |
| `docker` | the emulator that plays each game |
| `scripts` | build, try a game, try the app, try the whole way |

```bash
npm test
```

```bash
npm run test:atelier
```

[MIT](LICENSE), with [third-party software](THIRD_PARTY.md). An amateur project, not affiliated with Nintendo.
