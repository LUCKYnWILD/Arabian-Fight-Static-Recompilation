# How it works

Arabian Fight runs on Sega's System 32 board: a NEC V60 main CPU, a Z80 sound CPU, two YM3438
FM chips, an RF5C68 sample chip, a tile and sprite video system, and a protection CPU.

## The pipeline

```
arabfgt.zip --build_rom/gfx/sound--> maincpu.bin, tiles.bin, sprites.bin, soundrom.bin
MAME trace  --trace_seeds.py------> seeds.txt
maincpu.bin + seeds.txt --explore.py--> every V60 instruction that can be reached
                        --generate.py--> generated\*.c   (one C `case` per instruction address)
generated\*.c + runtime\*.c --Visual Studio--> play.exe
```

### Finding the code (`explore.py`)

Starting at the V60's reset address, it follows branches, calls and the CPU's vector table. It also
reads jump tables, routine addresses stored in memory, and pointer lists next to known routines.
Addresses seen in a MAME run, and any the finished game later hits that were missed
(`more_seeds.txt`), are added. Finally `generate.py` translates **every** address of the boot
ROM, so that no jump into it can be missed.

### Translating (`generate.py`, `v60/`)

`disassembler.py` decodes V60 instructions, `v60/lift.py` turns each into a small intermediate form,
and `v60/emit_c.py` writes C. The program is a `switch (cpu.pc)` with one case per address, spread
over many files. Calls and returns just set `cpu.pc`, so the V60's real stack is kept and
computed jumps work.

### The board (`runtime/`)

- `machine.c`, `io.c`: memory map, interrupts, timers, inputs, EEPROM, the protection RAM window.
- `video.c`: tiles, sprites, palette and mixing, following MAME's System 32 video.
- `boot.c`, `boot.h`: the frame loop. Before each instruction `game_tick` adds time (8 clocks) and
  takes interrupts when they are due. Video events (vblank, sprites) run on a 60 Hz schedule.
- `sound_cpu.c`, `z80.c`: the sound program is interpreted by a small Z80 core and kept in step with
  the main CPU. `sound.c` is the Z80's memory and ports; `sound_chips.c`, `ym3438.c`, `rf5c68.c` are
  the chips; `audio.c` mixes them to 48 kHz stereo.
- `play.c`: the SDL2 window, controls, fullscreen, picture options, audio output.
- `shots.c`: the headless mode used for screenshots during bring-up.

### The protection chip

The game talks to a V25 protection CPU through shared RAM. It is not emulated. Reads of the
shared RAM return the value the game's own checks are looking for at four known places in the
code (the approach MAME used before the protection CPU was emulated).

## Reference

MAME's `segas32.cpp` and `segas32_v.cpp` describe the hardware. The SegaSonic port
(github.com/cheviman/segasonic-port) shows the same technique on a smaller game.
