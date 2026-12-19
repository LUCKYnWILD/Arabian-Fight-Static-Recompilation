#!/usr/bin/env python3
"""Build Arabian Fight's sound ROM file (soundrom.bin) from your own arabfgt.zip.

Run:  py build_sound.py
"""
import os
from pathlib import Path

import build_rom

# Names and checksums from MAME's src/mame/sega/segas32.cpp
PROGRAM = ("epr-14596.ic36", 0xBD01FAEC)
SAMPLES = [("mpr-14595f.ic35", 0x100000, 0x5173D1AF),
           ("mpr-14594f.ic34", 0x200000, 0x01777645),
           ("mpr-14593f.ic24", 0x300000, 0xAA037047)]


def build(files):
    rom = bytearray(0x400000)
    # the 128K program chip repeats eight times through the first megabyte
    rom[0:0x100000] = build_rom.checked(files, PROGRAM[0], 0x20000, PROGRAM[1]) * 8
    for name, at, crc in SAMPLES:
        rom[at:at + 0x100000] = build_rom.checked(files, name, 0x100000, crc)
    return bytes(rom)


def main():
    # RecompLauncher builds in its own data folder; with ARABFGT_WORKDIR unset nothing changes
    folder = Path(os.environ.get("ARABFGT_WORKDIR") or Path(__file__).resolve().parent)
    (folder / "soundrom.bin").write_bytes(build(build_rom.read_zips(folder)))
    print("Wrote soundrom.bin")


if __name__ == "__main__":
    main()
