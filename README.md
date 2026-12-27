# Demon's Crest – native Windows port (static recompilation)

*[Português](LEIA-ME.md)*

The original SNES game code is translated to C ahead of time and compiled into a native Windows program. Video, DMA and sound hardware come from
[LakeSnes](https://github.com/angelo-wf/LakeSnes) (MIT). **No game data is included: you need your own Demon's Crest (USA) ROM.**

## Play

1. Download `DemonsCrest-Recomp.zip` from [Releases](https://github.com/NatanAnile/Demon-s-Crest-Recomp/releases) and extract it to a folder of your own.
2. Open `DemonsCrest.exe` and choose your ROM. Only the original American one works; modified ROMs and other regions are refused.

Nothing to install, no internet needed. Requires 64-bit Windows 10 (1903) or newer. The program is not digitally signed, so Windows may show a warning: *More info*, then *Run anyway*.

## Features

- In-game style menu with tabs, drawn at build time from your own ROM: full screen, window size, volume, music and sound effects on/off, language (English/Portuguese) and extras.
- Keyboard and gamepad remapping. The menu works with keyboard, gamepad and mouse.
- **F1** pauses the game instantly and opens the options.
- **Slowdown removal:** when the game cannot finish a frame in time, the console repeats it. Here the video clock waits for the game instead. Frames that were on time do not change. Music loading, which freezes the console for up to a second, is fast-forwarded.
- **Quick Swap:** L and R change the crest without pausing, only among the ones you have. Turn it off in *Extras*, change the buttons in *Controls*.
- **American or Japanese version:** the first Somulo fight as in each one (6 or 3 hits, leap and fireball). Texts do not change.
- Built-in **randomizer** (see below).
- Frame pacing locked to the monitor.
- Save states, fast forward, keyboard and gamepad.

## Randomizer

*Not in the 1.2.2 zip yet: for now, only when building from source.*

*Randomizer* in the main menu. It shuffles the game's items inside the program itself, using your original ROM: it neither creates nor asks for a modified ROM. The same seed name with the same options gives the same game as Demon's Crest Open Randomizer (DCOR) 0.3.5.

- **Simple:** mode (Limited, Classic and Classic Extra), difficulty 1 to 5, what opens the castle (5 Vellums, every boss, the 4 transformation crests or every HP) and extras: random starting crest, head butt as an item, skip Somulo and softlock prevention.
- **Advanced:** logic level, what goes into the pool, density, item removal, pace, priority per item and more. Options can be saved as `.json` presets, the same ones DCOR uses, in the `presets` folder.
- **Shopsanity** (Advanced): the spells and potions sold in shops become items to find, each map shop sells one random item, and money goes up to 9999.
- **Spoiler** on screen and, if you ask for it, as text in the `spoilers` folder.
- Progress lives in the **save states**, which carry the seed with them. The game's password does not store randomizer progress.
- Stuck? **Select** takes half your health on each press; at 1 health, it kills you.

## Build

Requirements: Windows 10+, Python 3.9+ with `pip install ninja pillow`, and Visual Studio 2022 with *Desktop development with C++*.

```powershell
python recomp.py setup "C:\path\Demon's Crest (USA).sfc"
python recomp.py all
python recomp.py play
```

The first build takes a few minutes. `python recomp.py` lists every command.

## Package for players

`python recomp.py package` builds `build/pacote/DemonsCrest-Recomp.zip`: one program that asks for the player's own ROM, recompiles the game to native x64 code in memory (copy-and-patch, about 0.1 s) and runs it. There is no interpreter loop, no compiler to install and no other program running. No ROM data is included, and only the original American ROM is accepted.

## Keys

| Key | Action | Key | Action |
|---|---|---|---|
| Arrows | move | F1 / Esc | options |
| X, Z, S, A | B, Y, A, X | F5 / F7 | save / load state |
| Q, W | L, R (crest swap) | F6 | next save slot (4) |
| Enter, Right Shift | Start, Select | F8 | slowdown removal on/off |
| Tab (hold) | fast forward, 8 speeds | F11 | full screen |
| P / N | pause / next frame | F9 | recompiled or interpreted code |

Game, crest swap, save, load, slot and fast forward keys can be changed in the *Controls* tab, for keyboard and gamepad.

## How it is checked

`recomp.py test` runs the recompiled game and an interpreter side by side and compares registers, RAM, VRAM and picture. `recomp.py menu` presses every option in the real program.
`recomp.py compare` checks scenes against BizHawk.
`recomp.py seeds` and `recomp.py rando` check the randomizer against DCOR, side by side; they need a copy of DCOR (`"dcor"` in `caminhos.json`).

**Do not publish** `gerado/`, `build/` or `saida/`: they are derived from the ROM (already in `.gitignore`).
Source comments are in Portuguese.

## Credits and license

Created by **Natan Anile** ([YouTube](https://www.youtube.com/@NatanAnile), [Twitch](https://www.twitch.tv/natan_anile)). Programming assistance: Claude Opus 5.6.

Thanks to the playtesters: BloodDJuan, GR_Planet, Thzero_On, MetroidGameplays, Asvel21.

The randomizer comes from Demon's Crest Open Randomizer (DCOR), also by Natan Anile, with Asvel collaborating on logic and ideas; FredYeye's work served as a reference for checking, with none of its code used.

Copyright (C) 2026 Natan Anile. This program is free software under the [GNU General Public License, version 3](LICENSE), and comes with no warranty.
What comes from others keeps its own license: `nucleo/` is adapted from LakeSnes, by angelo_wf and contributors (MIT, `nucleo/LICENSE.txt`), and the window font is Roboto (Apache 2.0, `pacote/fontes/`). SDL2 (zlib) is downloaded during the build.
The YouTube and Twitch logos belong to their owners and are only used to link to the channels.

Demon's Crest is a trademark of Capcom. All rights reserved. This is a non-profit fan project; the license does not cover the game, which is not included.
