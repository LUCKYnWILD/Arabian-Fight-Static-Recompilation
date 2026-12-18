# Arabian Fight static recompilation

A static recompilation of Sega's 1992 arcade game **Arabian Fight** (System 32) for Windows PC.
Your own ROM files are translated into C, built with Visual Studio, and run natively with sound,
fullscreen, picture options, remappable controls and game controller support.

> **Status: playable.** The whole game has been played from the first stage to "The End" and back
> to the attract mode only with 1 player so far. Sound and music work. 2, 3, 4 players have not been tested
yet but will be soon. It is early software: see *Known limits*.

**This project contains no game data.** You need your own copy of the arcade ROM set
(`arabfgt.zip`, as used by MAME). See [NOTICE.md](NOTICE.md).

## Screenshots

<p align="center"><img src="docs/screenshots/title-screen.png" alt="Title screen" width="560"></p>

<p align="center">
<img src="docs/screenshots/character-intro.png" alt="Sinbat special move" width="32%">
<img src="docs/screenshots/gameplay.png" alt="Gameplay" width="32%">
<img src="docs/screenshots/boss-intro.png" alt="Sazabi" width="32%">
</p>

Screenshots of the game running in this port. Arabian Fight and its artwork are the property of Sega;
they are shown here only to illustrate the project, which includes none of the game's data.

## Quick start

1. Get this project onto your PC (Code > Download ZIP on GitHub, then unzip it).
2. Install the two things it can't install for you (see *What you need*).
3. Double-click **`Play Arabian Fight.bat`**.

That's all. The launcher does the rest:

- **Finds your ROM.** It looks for `arabfgt.zip` in the project folder, then in a `roms` folder
  inside it, in the folder above it, and in your Downloads folder. If it isn't in any of those, a
  window opens so you can pick it. Your file is only copied, never changed or moved.
- **Makes the game's data files** from your ROM (checking them against MAME's checksums).
- **Finds Python and the Visual Studio C++ compiler** by itself, so no special command prompt is needed.
- **Downloads SDL2** (the window, sound and controller library) if it isn't already there.
- **Translates the game, builds it, and starts it.**

The first run takes several minutes, and the game may close and reopen by itself a few times while it
finds code the translator hadn't seen yet. That is normal.

Later runs start straight away, and `play.exe` gets created after the game is built and can be used to start
the game directly for future runs.

`Play Arabian Fight.bat rebuild` builds everything again.

If something goes wrong, the window stays open and says what to do. The steps by hand, and
troubleshooting, are in [docs/building.md](docs/building.md).

## What you need

- Windows 10 or 11
- Your `arabfgt.zip` (the World version is the one tested)
- [Python 3](https://www.python.org/downloads/) (tick "Add python.exe to PATH" when installing)
- Visual Studio with the "Desktop development with C++" workload (the free Community edition is fine)
- SDL2 (SDL 2, not 3): `Play Arabian Fight.bat` downloads it for you
- Optional: [MAME](https://www.mamedev.org/), once, to record where the game's code is
  (see [docs/building.md](docs/building.md)). Without it the first build just restarts a few more times.

## Controls

Everything can be changed in `controls.txt`, created on the first run. Edit it in Notepad and press
**F5** in the game to read it again.

| | Keyboard player 1 | Keyboard player 2 | Controller |
|---|---|---|---|
| Move | Arrow keys | I J K L | D-pad or left stick |
| Attack / Jump | Z / X | N / M | X or Y / A or B |
| Coin / Start | 5 / 1 | 6 / 2 | Back / Start |

Players 3 and 4 use controllers (Start joins); they have no keyboard keys until you give them some
in `controls.txt`. Up to four controllers are picked up in the order Windows lists them.

| Key | What it does |
|---|---|
| **Alt + Enter** | Borderless fullscreen on and off (Alt + Tab works as usual). Remembered. |
| **F9** | Window size: 640x448 up to 3840x2160 (4K); sizes too big for your screen are skipped |
| **F10** | Scaling: sharp at any size, sharp in whole-number sizes, or smooth |
| **F8** | Scanlines: off, light, strong |
| **F6 / F7** | Volume down / up (saved in `controls.txt`) |
| **F5** | Read `controls.txt` again |
| **F2** / **9** | Test menu / service button |
| **Esc** | Quit |

Your choices are kept in small text files next to the game: `controls.txt` (keys, buttons, volume),
`picture.txt` (size, scaling, scanlines), `fullscreen.txt`, and `eeprom.bin` (the game's own settings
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
| `Play Arabian Fight.bat`, `launcher\` | The one-click launcher and its helper scripts |
| `build_rom.py`, `build_gfx.py`, `build_sound.py` | Make the data files from your ROM zip |
| `trace_seeds.py`, `explore.py`, `generate.py`, `disassembler.py`, `v60\` | Find the game's code and translate it to C |
| `runtime\`, `include\` | The System 32 board, video, sound and the SDL2 window |
| `docs\`, `NOTICE.md`, `third_party\` | Documentation, credits and licences |

`generated\`, `play.exe`, the `.bin` data files and your ROM zip are made on your PC and are never
part of this project.

## Known limits

- Timing is approximate (about 8 clocks per instruction), not cycle accurate.
- The protection chip is faked: the game gets the answers it checks for, not a real emulation.
- Sound has been checked by ear only, not compared with MAME sample for sample.
- Four-player mode and all four characters have had little testing, and so far there has been
  no accuracy comparison with MAME. Both are on the to-do list.
- No save states, no rewind, no shaders.
- Tested on one Windows machine so far. A build from an empty folder with `Play Arabian Fight.bat`
  works there.

## Contributing

Bug reports are welcome. Say what you did and what you expected, and attach `boot_report.txt`
(it holds only addresses and counters, no game data). **Never attach ROMs, `.bin` files, `generated\`
or `code.txt`.**
