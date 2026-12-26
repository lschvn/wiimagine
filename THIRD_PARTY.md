# Third-party software

Only the font below is in this repository. The rest is downloaded by Docker the first time you build.

| What | Used for | Licence |
| --- | --- | --- |
| [M PLUS Rounded 1c](https://fonts.google.com/specimen/M+PLUS+Rounded+1c) | every word on the Wii and on the pages (`design/fonts`, subset, and the letters baked from it in `wii/art`) | SIL Open Font License 1.1, see `design/fonts/OFL.txt` |
| [devkitPPC, libogc, libfat, newlib](https://github.com/devkitPro) | the compiler and libraries linked into the Wii app and the games | their own licences, shipped in the `devkitpro/devkitppc` image |
| [Dolphin](https://dolphin-emu.org) | plays each game before it reaches the Wii, and reads disc images (Debian package, run as a separate program) | GPL-2.0-or-later |
| [Hermes Agent](https://github.com/NousResearch/hermes-agent) | writes the games; installed separately, run as a separate program | its own licence |

The tool image is pinned by digest in `scripts/commun.sh` and `server/src/containers.ts`.

Wii is a trademark of Nintendo. This is an amateur project, not made, approved or supported by Nintendo.
It contains no Nintendo code, key, picture or game data.
