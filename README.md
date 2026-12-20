# Arabian Fight static recompilation

<a href="[https://recomplauncher.com](https://recomplauncher.com/game/arabian-fight-static-recompilation)"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>

A static recompilation of Sega's 1992 arcade game **Arabian Fight** (System 32) for Windows PC.
Your own ROM files are translated into C, built with Visual Studio, and run natively with sound,
fullscreen, picture options, remappable controls and game controller support.

> **Status: playable.** The whole game has been played from the first stage to "The End" and back
> to the attract mode only with 1 player tested so far. Sound and music work with seemingly no major issues.
It is early software: see *Known limits*.

**This project contains no game data.** You need your own copy of the arcade ROM set
(`arabfgt.zip`, as used by MAME). See [NOTICE.md](NOTICE.md).

## Screenshots

<p align="center"><img src="docs/screenshots/TitleScreen.png" alt="Title screen" width="560"></p>

<p align="center">
<img src="docs/screenshots/SinbatSpecial.png" alt="Sinbat special move" width="32%">
<img src="docs/screenshots/Gameplay.png" alt="Gameplay" width="32%">
<img src="docs/screenshots/Sazabis.png" alt="Sazabi" width="32%">
</p>

Screenshots of the game running in this port. Arabian Fight and its artwork are the property of Sega;
they are shown here only to illustrate the project, which includes none of the game's data.

## What you'll need (prerequisites):

- Windows 10 or 11
- Your `arabfgt.zip` (the World version is the one tested)
- [Python 3](https://www.python.org/downloads/) (tick "Add python.exe to PATH" when installing)
- [Visual Studio](https://visualstudio.microsoft.com/downloads/) (the free Community edition is fine) with the ["Desktop development with C++" workload](https://learn.microsoft.com/en-us/cpp/build/vscpp-step-0-installation?view=msvc-180)
- SDL2 (SDL 2, not 3): **`Build Arabian Fight.bat`** downloads it for you automatically
- Optional: [MAME](https://www.mamedev.org/), once, to record where the game's code is
  (see [docs/building.md](docs/building.md)). Without it the first build just restarts a few more times.

## Quick start

1. Head to [Releases](https://github.com/LUCKYnWILD/Arabian-Fight-Static-Recompilation/releases/latest) and download the Windows zip (**`ArabianFight-v…-Windows-x64.zip`**) to your Windows PC and extract it into a folder or (Code > Download ZIP on GitHub, then unzip it).
2. Install the two necessary prerequisites: ([Python 3](https://www.python.org/downloads/) & [Visual Studio](https://visualstudio.microsoft.com/downloads/)), this project cannot install these for you (see *What you'll need:* section above).
3. Put your `arabfgt.zip` arcade ROM in the main game project folder alongside the other project files you just extracted and then Double-click either **`ArabianFight.exe`** or **`Build Arabian Fight.bat`**. Both files effectively do the same thing. **`ArabianFight.exe`** can then be used to re-launch the game on future starts.

That is all and the launcher does the rest!

- **Finds your ROM.** It looks for `arabfgt.zip` in the project folder, then in a `roms` folder
  inside it, in the folder above it, and in your Downloads folder. If it isn't in any of those, a
  window opens so you can pick it. Your file is only copied, never changed or moved.
- **Makes the game's data files** from your ROM (checking them against MAME's checksums).
- **Finds Python and the Visual Studio C++ compiler** by itself, so no special command prompt is needed.
- **Downloads SDL2** (the window, sound and controller library) if it isn't already there.
- **Translates the game, builds it, and starts it.**

The first run can take several minutes and the game may close and reopen by itself a few times while it
finds code the translator hasn't seen yet. This is normal and you can either let the attract mode play for a bit,
play the game, and/or close the game at any moment during this time, it will not break anything.

Running the command: **`Build Arabian Fight.bat rebuild`** within a cmd window within your project folder will build
the game again and relaunches the game once it finishes. (This is only necessary if you need to re-build the game
again because you want to or if there is a problem with your previous build).

If something goes wrong, the window stays open and says what to do. The steps by hand, and
troubleshooting, are in [docs/building.md](docs/building.md).

## Play with RecompLauncher

This project works with [RecompLauncher](https://recomplauncher.com): the release zip carries a
`recomplauncher.json`, so the launcher can install the game, set it up from your own ROM and keep it
up to date. Once the game is listed there:

1. Install it from RecompLauncher and pick your `arabfgt.zip` when it asks. The zip is only read, never
   changed or moved, and nothing is downloaded.
2. Wait while it builds the game on your PC. This needs the same two programs as the steps above
   ([Python 3](https://www.python.org/downloads/) and Visual Studio with "Desktop development with C++"),
   and takes several minutes the first time. After an update it only builds again if the game's code changed.
3. Press Play.

Your saves and settings (`eeprom.bin`, `controls.txt`, `picture.txt`, `fullscreen.txt`) are kept in the
game's `recompdata\game` folder, and RecompLauncher backs them up. More in [docs/recomplauncher.md](docs/recomplauncher.md).

## Controls

Everything can be changed in `controls.txt`, created on the first run. Edit it in Notepad and press
**F5** in the game to read it again.

| | Controller | Keyboard player 1 | Keyboard player 2 |
|---|---|---|---|
| Move | D-pad or left stick | Arrow keys | I J K L |
| Attack | X or Y | Z | N |
| Jump | A or B | X | M |
| Coin | Back | 5 | 6 |
| Start | Start | 1 | 2 |

Players 3 and 4 use controllers (Start joins); they have no keyboard keys until you give them some
in `controls.txt`.

Up to four controllers are picked up in the order Windows lists them following the order in which they
are connected to your PC. The button mappings for all players (1-4) follow the table above unless they are changed
in the `controls.txt`.

| Key | What it does |
|---|---|
| **Alt + Enter** | Borderless fullscreen on and off (Alt + Tab works as usual). Remembered. |
| **F9** | Window size: 640x448 up to 3840x2160 (4K); sizes too big for your screen are skipped |
| **F10** | Scaling: sharp at any size, sharp in whole-number sizes, or smooth |
| **F11** | Picture shape: the arcade's 4:3, 16:9 with blurred sides (nothing is stretched), or an experimental wider view that shows extra stage on each side (some stages look out of place there). In the two 16:9 choices, **F9** cycles the 16:9 window sizes |
| **F8** | Scanlines: off, light, strong |
| **F6 / F7** | Volume down / up (saved in `controls.txt`) |
| **F5** | Read `controls.txt` again |
| **F2** / **9** | Test menu / service button |
| **Esc** | Quit |

Your choices are kept in small text files next to the game: `controls.txt` (keys, buttons, volume),
`picture.txt` (size, scaling, scanlines, picture shape), `fullscreen.txt`, and `eeprom.bin` (the game's own settings
and high scores).

## Sound

The game's Z80 sound program is run as it is, driving models of the board's two YM3438 FM chips and
its RF5C68 sample chip, mixed to 48 kHz stereo. Music, effects and voices work.

## How it works

See [docs/how-it-works.md](docs/how-it-works.md). In one paragraph: the game's NEC V60 code is
followed from its start address (plus the addresses seen in a MAME run, and any the game finds
missing while you play), each instruction becomes a piece of C, and a small model of the System 32
board (video, inputs, interrupts, timers) runs it. The Z80 sound program is interpreted, and drives
the sound chip models.

## What's in the project

| | |
|---|---|
| `Build Arabian Fight.bat`, `launcher\build_and_run.bat` and the other files in `launcher\` | The one-click launcher and its helper scripts |
| `build_rom.py`, `build_gfx.py`, `build_sound.py` | Make the data files from your ROM zip |
| `trace_seeds.py`, `explore.py`, `generate.py`, `disassembler.py`, `v60\` | Find the game's code and translate it to C |
| `runtime\`, `include\` | The System 32 board, video, sound and the SDL2 window |
| `recomplauncher.json`, `launcher\ArabianFight.c`, `launcher\prepare.py` | RecompLauncher support: its setup file, the small program it starts, and the setup step |
| `tools\` | Makes the release zip |
| `docs\`, `NOTICE.md`, `third_party\` | Documentation, credits and licences |

`generated\`, `Play Arabian Fight.exe`, the `.bin` data files and your ROM zip are made on your PC and are never
part of this project.

## Known limits

- Timing is approximate (about 8 clocks per instruction), not cycle accurate.
- The protection chip is faked: the game gets the answers it checks for, not a real emulation.
- Sound has been checked by ear only, not compared with MAME sample for sample.
- Four-player mode and all four characters have had little testing, and so far there has been
  no accuracy comparison with MAME. Both are on the to-do list.
- No save states, no rewind, no shaders.
- The RecompLauncher support has not been tried inside RecompLauncher itself yet.
- Tested on one Windows machine so far. A build from an empty folder with `Build Arabian Fight.bat`
  works there.

## Credit & thank you

This project would not exist without the **[SegaSonic port](https://github.com/cheviman/segasonic-port)**
by Sebastian Toyos (`cheviman`), a static recompilation of SegaSonic the Hedgehog that runs on the same
Sega System 32 board. It laid the groundwork that made this port possible, and its BSD-3-Clause
licence let us build on it. From it came:

- the V60 disassembler and the translator that turns V60 instructions into C
- the V60 runtime that the translated code runs on
- the System 32 board model: memory map, interrupts, timers, inputs and EEPROM
- the tile and sprite video code
- the YM3438 and RF5C68 sound chip models and the sound board's memory and ports

What is specific to Arabian Fight is built on top of that: finding this game's code, its protection
handling, the extra input chip for players 3 and 4, the Z80 sound CPU interpreter, the SDL2 window,
controls and picture options, and the one-click launcher.

Thanks also to the **[MAME](https://www.mamedev.org/)** team, whose System 32 emulation documents
the hardware and is the reference everything here is checked against, and to Aaron Giles for
**[ymfm](https://github.com/aaronsgiles/ymfm)**, whose sound chip behaviour the YM3438 model follows. Full
credits and licences are in [NOTICE.md](NOTICE.md).

## Contributing

Bug reports are welcome. Say what you did and what you expected, and attach `boot_report.txt`
(it holds only addresses and counters, no game data). **Never attach ROMs, `.bin` files, `generated\`
or `code.txt`.**
