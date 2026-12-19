# Credits and licences

This project stands on other people's work. Please keep these notices with any copy.

| Part | From | Licence |
|---|---|---|
| V60 disassembler and translator (`disassembler.py`, `v60/`), the V60 runtime headers (`include/v60/`), the System 32 machine model and video (`runtime/machine.c`, `io.c`, `video.c`, `cpu.c`, `include/s32/`), and the sound board glue (`runtime/sound.c`, `sound_chips.c`, `include/sound/`) | The SegaSonic port by Sebastian Toyos (github.com/cheviman/segasonic-port), adapted here for Arabian Fight | BSD-3-Clause: `third_party/LICENSE-segasonic-port.txt` |
| YM3438 and RF5C68 sound chips (`runtime/ym3438.c`, `rf5c68.c`) | Written for the SegaSonic port to match ymfm and MAME sample for sample | BSD-3-Clause, as above. ymfm itself (Aaron Giles): `third_party/LICENSE-ymfm.txt` |
| System 32 hardware behaviour | MAME (`segas32.cpp`, `segas32_v.cpp`, the V60 core and disassembler), used as a reference and, in the port, as the model for the code above | See `third_party/NOTE-mame-sources.txt`. No MAME source is included here |
| Z80 interpreter (`runtime/z80.c`) | Written for this project | BSD-3-Clause (this project's licence) |
| Everything else | This project | BSD-3-Clause |

SDL2 (libsdl.org, zlib licence: `third_party/LICENSE-SDL2.txt` in release zips) is not part of this repository. `Build Arabian Fight.bat` downloads it, and the RecompLauncher release zip includes SDL2's Visual C++ files so setup downloads nothing.

## Not included, on purpose

This repository contains **no game data**: no ROMs, no code or data made from them, and no
program built from them. To use it you need your own legally obtained copy of the Arabian Fight
arcade ROM set (the `arabfgt.zip` that MAME uses).

Arabian Fight and System 32 belong to Sega. This project is unofficial and has no connection
with Sega or with MAME.
