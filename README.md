# Demon's Crest – native Windows port (static recompilation)

*[Português](LEIA-ME.md)*

The original SNES game code is translated to C ahead of time and compiled into a native Windows program. Video, DMA and sound hardware come from
[LakeSnes](https://github.com/angelo-wf/LakeSnes) (MIT). **No game data is included: you need your own Demon's Crest (USA) ROM.**

## Play

1. Download `DemonsCrest-Recomp-VERSION.zip` from [Releases](https://github.com/NatanAnile/Demon-s-Crest-Recomp/releases) and extract it to a folder of your own.
2. Open `DemonsCrest-VERSION.exe` and choose your ROM. Only the original American one works; modified ROMs and other regions are refused.
3. Wait for the build: the game is translated from your ROM to C and compiled on your computer. It takes about 1 minute and only happens the first time (and once per new version).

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

*Included in the zip from version 1.3.0 on.*

It shuffles the game's items: in every seed, crests, HPs, talismans and the rest move around. It runs inside the program itself, using your original ROM: it neither creates nor asks for a modified ROM.

### Getting started

1. In the main menu, open **Randomizer**.
2. Pick the options. The **Simple** tab is enough to play; **Advanced** is for those who want full control. The tab that is open when you click *Play* is the one used.
3. Type a seed name or click **Roll**.
4. Click **Play**. **Spoiler** shows where every item is, if you want to look.

**To play the same seed as someone else**, both need the same name, the same options and the same version of this program.

### Modes

| Mode | What is shuffled |
|---|---|
| Limited | crests, Potions, Vellums and talismans |
| Classic | the same, plus the HPs |
| Classic Extra | the same, plus HP refills and 20G coins |
| Insane | Classic Extra plus 24 more spots, one per room |

In **Insane**, for each of 24 rooms the seed picks one pot, window, gargoyle, tombstone, bone pile or statue that *may* hold an item. There is never more than one of those items per room; a spot without an item gives the game's regular drop.

Difficulty goes from 1 to 5 and changes where strong items land and which tricks the route may require. The screen explains each level.

### Goal: what unlocks the Phalanx fight

| Goal | What to do |
|---|---|
| 5 Vellums | find the 5 Vellums |
| All Bosses | beat the 15 bosses (Trio the Pago, from the minigame, does not count) |
| Random Bosses | beat the bosses the seed picks, from 4 to 12; you choose how many |
| All 4 Main Crests | find Earth, Air, Water and Time (not available on difficulty 5) |
| All HP | find every HP placed outside the castle |
| All Talismans | find every talisman placed outside the castle |

Normally Phalanx's castle only appears on the map once the goal is met. With **Open Phalanx** it is there from the start, but the fight is not: if something is missing, Phalanx says what it is and throws you back to the map.

With **Random Bosses**, the Spoiler tells you which bosses were picked. With Open Phalanx, he lists their names too.

### Final boss

| Option | How the game ends |
|---|---|
| Phalanx | at Phalanx, like the original |
| Dark Demon (Heaven Crest) | Phalanx only fights up to his 2nd form and drops the Heaven Crest, which grants the Infinity form. It opens Dark Demon's castle on the map, and the game ends with him |
| Dark Demon (direct) | Dark Demon's castle is on the map from the start. Phalanx becomes optional: beating him gives no item and only returns you to the map |

Reaching Dark Demon takes the Earth Crest, something that breaks blocks (Buster, Time or Water), the Air Crest or Tornado to climb, and the head butt.

### Extras

- **Anti-Softlock Prevention:** changes parts of the map where you could get stuck. Always on at difficulty 5.
- **Skip Somulo:** skips the opening fight and starts in the first stage.
- **Randomize starting Crest:** you start with Fire, Buster, Claw or Earth, at random. If it is not Fire, Fire becomes an item to find.
- **Randomize Head Butt:** the head butt only works with the Skull talisman equipped.
- **Open Phalanx:** explained under *Goal*.

### Advanced tab

- Chooses what goes into the pool, the logic level, density, item removal, pace, the priority of each item and more. Every field is explained on the screen itself.
- **Shopsanity:** the spells and potions sold in shops become items to find, each map shop sells one random item, and money goes up to 9999.
- **Presets:** options can be saved as `.json` files in the `presets` folder. Those made by Demon's Crest Open Randomizer (DCOR) open here.

### Good to know

- **Save with F5.** Progress lives in the **save states**, which carry the seed with them. The game's password does not store randomizer progress.
- **Stuck?** **Select** takes half your health on each press; at 1 health, it kills you.
- The spoiler can also be saved as text, in the `spoilers` folder.

### Differences from DCOR

The randomizer grew out of DCOR 0.3.5, but **the same seed no longer gives the same game in both**. What changed here:

- The logic only counts on an item inside a pot once you can already have something that breaks pots on the ground: Buster, Demon Fire, Vellum, Air, Earth, Water or Time. The Fire shot alone does not count.
- Insane mode, the Random Bosses and All Talismans goals, Dark Demon as the final boss and Open Phalanx only exist here. A preset using these options does not work the same in DCOR.

## Build

Requirements: Windows 10+, Python 3.9+ with `pip install ninja pillow`, and Visual Studio 2022 with *Desktop development with C++*.

```powershell
python recomp.py setup "C:\path\Demon's Crest (USA).sfc"
python recomp.py all
python recomp.py play
```

The first build takes a few minutes. `python recomp.py` lists every command.

## Package for players

`python recomp.py package` builds `build/pacote/DemonsCrest-Recomp-VERSION.zip`: the program plus a Clang compiler. On the player's computer, it:

1. asks for the ROM and checks that it is the original American one;
2. translates the game code from 65816 to C (`src/traduz.c`, about 7 MB of C);
3. compiles it with Clang and links everything into `jogo.dll` (`src/compila.c`);
4. runs the compiled game next to the interpreter for 900 frames as a check, and opens it.

The C goes from memory straight to the compiler: during the build only `jogo.a` (deleted right after) and `jogo.dll` touch the disk, one at a time, at about 2 MB per second. The zip contains no ROM data. `python recomp.py testpackage` uses the zip as a player would.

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
`recomp.py seeds` and `recomp.py rando` check the randomizer against DCOR, side by side, using DCOR 0.3.5's own logic; they need a copy of DCOR (`"dcor"` in `caminhos.json`).
`recomp.py insano` breaks every Insane mode spot in the running game (checking the spot list against the ROM needs the separate decompilation project and is skipped without it), and `recomp.py fim` plays Dark Demon and Open Phalanx from the map to the ending.

**Do not publish** `gerado/`, `build/` or `saida/`: they are derived from the ROM (already in `.gitignore`).
Source comments are in Portuguese.

## Credits and license

Created by **Natan Anile** ([YouTube](https://www.youtube.com/@NatanAnile), [Twitch](https://www.twitch.tv/natan_anile)). Programming assistance: Claude Opus 5.6.

Thanks to the playtesters: BloodDJuan, GR_Planet, Thzero_On, MetroidGameplays, Asvel21.

The randomizer comes from Demon's Crest Open Randomizer (DCOR), also by Natan Anile, with Asvel collaborating on logic and ideas; FredYeye's work served as a reference for checking, with none of its code used.

Copyright (C) 2026 Natan Anile. This program is free software under the [GNU General Public License, version 3](LICENSE), and comes with no warranty.
What comes from others keeps its own license: `nucleo/` is adapted from LakeSnes, by angelo_wf and contributors (MIT, `nucleo/LICENSE.txt`), and the window font is Roboto (Apache 2.0, `pacote/fontes/`). SDL2 (zlib) and Clang/LLVM (Apache 2.0 with LLVM exceptions) are downloaded during the build.
The YouTube and Twitch logos belong to their owners and are only used to link to the channels.

Demon's Crest is a trademark of Capcom. All rights reserved. This is a non-profit fan project; the license does not cover the game, which is not included.
