# Arabian Fight static recompilation

A static recompilation of Sega's 1992 arcade game **Arabian Fight** (System 32) for Windows PC.
Your own ROM files are translated into C, built with Visual Studio, and run natively with sound,
picture options and game controller support.

> **Status: playable.** The whole game has been played from the first stage to "The End" and back
> to the attract mode. Sound and music work. It is early software: see *Known limits*.

**This project contains no game data.** You need your own copy of the arcade ROM set
(`arabfgt.zip`, as used by MAME). See [NOTICE.md](NOTICE.md).

## What you need

- Windows 10 or 11
- [Python 3](https://www.python.org/downloads/)
- Visual Studio with the "Desktop development with C++" workload
- [SDL2](https://github.com/libsdl-org/SDL/releases) development files for Visual C++ (`SDL2-devel-2.x.x-VC.zip`; SDL 2, not 3): `Play Arabian Fight.bat` downloads them for you
- Optional: [MAME](https://www.mamedev.org/), to record where the game's code is (see docs/building.md); it makes the first build faster
- Your `arabfgt.zip`, in the project folder

## Quick start

Put your `arabfgt.zip` in the project folder (or leave it anywhere; you will be asked) and
double-click **`Play Arabian Fight.bat`**. It finds Python and Visual Studio, makes the data files
from your ROM, downloads SDL2, builds the game and starts it. The first run takes several minutes
and may restart a few times by itself; later runs start at once.

You still need Python and Visual Studio (C++) installed: the game is built on your PC from your own
ROM, so that no game code has to be shared. Those steps by hand, and what to do if something goes
wrong, are in [docs/building.md](docs/building.md). The manual steps, in short:

1. `py build_rom.py`, `py build_gfx.py`, `py build_sound.py` turn your ROM zip into the files the game reads.
2. Record a MAME run of the game and turn it into a list of code addresses (`trace_seeds.py`).
3. In "x64 Native Tools Command Prompt for VS", run `play.bat`. It translates the game, builds it, and starts it.

## Controls

Everything can be changed in `controls.txt` (created on first run; F5 reads it again).

| | Keyboard player 1 | Keyboard player 2 | Controller |
|---|---|---|---|
| Move | Arrow keys | I J K L | D-pad or left stick |
| Attack / Jump | Z / X | N / M | X or Y / A or B |
| Coin / Start | 5 / 1 | 6 / 2 | Back / Start |

Players 3 and 4 use controllers (Start joins). Other keys: **Alt+Enter** borderless fullscreen,
**F9** window size (up to 4K), **F10** scaling (sharp / whole-number / smooth), **F8** scanlines,
**F6 / F7** volume, **F2** test menu, **9** service, **Esc** quit.

## How it works

See [docs/how-it-works.md](docs/how-it-works.md). In one paragraph: the game's NEC V60 code is
followed from its start address (plus the addresses seen in a MAME run), each instruction becomes a
piece of C, and a small model of the System 32 board (video, inputs, interrupts, timers) runs it.
The Z80 sound program is interpreted, and drives YM3438 and RF5C68 chip models.

## Known limits

- Timing is approximate (about 8 clocks per instruction), not cycle accurate.
- The protection chip is faked: the game gets the answers it checks for, not a real emulation.
- Four-player mode and all four characters have had little testing.
- Sound has been checked by ear only, not compared with MAME sample for sample.
- No save states, no rewind, no shaders.
- Tested on one Windows machine so far. A build from an empty folder with `Play Arabian Fight.bat` works there.
- Four-player mode, all four characters, and an accuracy comparison with MAME are still on the to-do list.

## Contributing

Bug reports are welcome. Say what you did, what you expected, and attach `boot_report.txt`
(it contains no game data). **Never attach ROMs, `.bin` files, `generated/` or `code.txt`.**
