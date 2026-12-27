DEMON'S CREST - NATIVE VERSION FOR WINDOWS

HOW TO PLAY
1. Extract the whole folder from the .zip to a place of your own (Documents, Desktop).
2. Open DemonsCrest-{versao}.exe.
3. Choose your ROM. Only the original American one works: Demon's Crest (USA), .sfc or .smc.
4. Wait for the build: the game is translated from your ROM and compiled on your computer. It takes about
   1 minute, longer on old computers, and only happens the first time. After that the game opens right away.

ALREADY HAVE AN OLDER VERSION? Extract over its folder: options and save states are kept. It builds the game
again by itself. The old version's program (DemonsCrest.exe) can be deleted.

The ROM is not included. It is never copied or uploaded: the game reads it from where it is, so do not delete it.
Modified ROMs (hacks, translations, randomizers) and versions from other regions are refused.
No other ROM is needed to play randomized: the randomizer is built in.

Requires 64-bit Windows 10 (version 1903) or newer, and 60 MB free besides the folder itself.
Windows may warn that the program is unknown, because it is not digitally signed:
"More info" and "Run anyway".

KEYS (you can change them in Options, Controls tab)
Arrows: move              X, Z, S, A: Super Nintendo B, Y, A, X
Q, W: change crest        Enter, Right Shift: Start, Select
F1 or Esc: options        F5, F7, F6: save, load, change slot
Tab (hold): fast forward  F8: remove slowdown      F11: full screen

RANDOMIZER
It shuffles the game's items. In the main menu, open Randomizer:
1. Pick the options. The Simple tab is enough to play. The tab that is open when you click Play is the one used.
2. Type a seed name or click Roll.
3. Click Play. Spoiler shows where every item is, if you want to look.
To play the same seed as someone else: same name, same options and same version of this program.
The randomizer grew out of Demon's Crest Open Randomizer (DCOR) 0.3.5, but the same seed no longer gives the
same game there.

MODES
Limited: crests, Potions, Vellums and talismans.
Classic: the same, plus the HPs.
Classic Extra: the same, plus HP refills and 20G coins.
Insane: Classic Extra plus 24 more spots, one per room (pot, window, gargoyle, tombstone, bones or statue).

GOAL (what unlocks the Phalanx fight)
His castle only appears on the map once the goal is met.
Random Bosses: the seed picks 4 to 12 bosses. Which ones: in the Spoiler.
Open Phalanx (in Extras): the castle is there from the start. If something is missing, Phalanx says what it is,
or lists the picked bosses, and throws you back to the map.

FINAL BOSS
Phalanx: like the original game.
Dark Demon (Heaven Crest): Phalanx only goes up to his 2nd form and drops the Heaven Crest, which opens Dark
Demon's castle on the map. The game ends with him.
Dark Demon (direct): his castle is on the map from the start. Phalanx becomes optional and gives no item.

GOOD TO KNOW
Save with F5: randomizer progress is only kept in save states, not in the game's password.
Stuck? Select takes half your health on each press; at 1 health, it kills you.
Presets are kept in the presets folder, and the text spoiler in the spoilers folder.

SAFETY
The program installs nothing and does not use the internet. During the build it runs the compiler found in the
compilador folder (Clang and LLD, the official LLVM ones); other than that, it only opens your browser if you
click the icons in About. In its own folder it only creates the compiled game (jogo.dll), the settings, the save
states, the menu art (menu.dat) and logs (montador.log and faltas.txt). During the build there is also a jogo.a,
deleted at the end. The presets and spoilers folders only appear if you use
Presets or save the spoiler.
The code is open: https://github.com/NatanAnile/Demon-s-Crest-Recomp

IF THE BUILD FAILS
The reason is in montador.log. The most common one is an antivirus blocking the compiler.

DO NOT SHARE the folder after the build: jogo.dll and menu.dat come from your ROM. To give the game to someone,
use the original .zip.

CREDITS
Created by Natan Anile. Programming assistance: Claude Opus 5.6.
YouTube: https://www.youtube.com/@NatanAnile   Twitch: https://www.twitch.tv/natan_anile
Thanks to the playtesters: BloodDJuan, GR_Planet, Thzero_On, MetroidGameplays, Asvel21.
Randomizer: DCOR, by Natan Anile, with Asvel collaborating on logic and ideas.
Console core: LakeSnes, by angelo_wf and contributors. Window, sound and gamepad: SDL2.
Compiler: Clang and LLD, from the LLVM project (llvm-mingw distribution).
Demon's Crest is a trademark of Capcom. All rights reserved.
This is a non-profit fan project.

LICENSE
Copyright (C) 2026 Natan Anile. Free software under the GNU GPL version 3, with no warranty (licencas\GPL-3.0.txt).
The license does not cover the game, which belongs to Capcom and is not included.
The licenses of everything included are in the licencas folder.
