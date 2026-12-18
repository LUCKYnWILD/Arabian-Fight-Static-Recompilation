# Building

## The easy way

Double-click `Play Arabian Fight.bat`. It looks for `arabfgt.zip` in this folder, in `roms\`, in the
folder above and in Downloads, and opens a file picker if it is not there. Then it makes the data
files, downloads SDL2 if needed, finds Visual Studio's compiler, builds the game and runs it.
It copies your ROM, never changes it. `Play Arabian Fight.bat rebuild` builds everything again.

If you skip the MAME recording below, the first build may restart several more times while the game
finds code the translator hasn't seen yet. Each restart adds an address and tries again, so it
finishes by itself; it only takes longer.

## The same steps by hand

Everything happens in one folder (the project folder). Commands starting with `py` can be run in
any command prompt there; `play.bat` and `build.bat` need the **x64 Native Tools Command Prompt for VS**
(Start menu, under Visual Studio).

## 1. Your ROMs

Put your `arabfgt.zip` in the project folder, then:

```
py build_rom.py
py build_gfx.py
py build_sound.py
```

Each checks the files against MAME's checksums. `build_rom.py` writes `maincpu.bin` (the program),
`build_gfx.py` writes `tiles.bin` and `sprites.bin`, `build_sound.py` writes `soundrom.bin`.
The World version is the one tested.

## 2. Record where the code is

A static recompiler must know where the game's code is. Some of it can't be found by reading
(jump tables, addresses worked out at run time), so we record a run in MAME:

```
mame arabfgt -debug -window
```

In the debugger window type `trace boot.tr,mainpcb:maincpu` and press Enter, then `go`. Play the
attract mode, start a game, play through a few stages, die once and continue, and quit MAME.
Copy `boot.tr` to the project folder and run:

```
py trace_seeds.py boot.tr > seeds.txt
```

The more of the game you play while recording, the fewer gaps are left. Gaps that remain are
found automatically in step 4.

## 3. SDL2

Download `SDL2-devel-2.x.x-VC.zip` and unzip it into the project folder, so that a folder named
`SDL2-2.x.x` is next to `play.bat`.

## 4. Build and play

In the x64 Native Tools Command Prompt, in the project folder:

```
play.bat
```

It runs `generate.py` (follows the code and writes C into `generated\`), builds `play.exe`, and
starts it. If the game reaches code the translator hasn't seen, it writes the address to
`more_seeds.txt`, closes, and `play.bat` translates and builds again by itself (up to 40 rounds).
After a few rounds this stops happening. Use `play.bat rebuild` after changing any source file.

`play.exe` can then be run directly. `boot_report.txt` is written when it closes.

## Troubleshooting

- *"SDL2 not found"*: the SDL2 folder must be inside the project folder and contain `include\SDL.h`.
- *"Missing file in your zip" / "does not match MAME's copy"*: your ROM set differs from MAME's `arabfgt`.
- *Build errors*: read `build.log`.
- *No sound*: `soundrom.bin` is missing; run `py build_sound.py`.
