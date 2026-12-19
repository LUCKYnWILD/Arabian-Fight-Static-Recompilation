#!/usr/bin/env python3
"""Build Arabian Fight's graphics files (tiles.bin, sprites.bin) from your own arabfgt.zip.

Run:  py build_gfx.py
"""
import os
from pathlib import Path

import build_rom

# Names and checksums from MAME's src/mame/sega/segas32.cpp
TILES = [("mpr-14599f.ic14", 0x94F1CF10), ("mpr-14598f.ic5", 0x010656F3)]
SPRITES = [
    (0x000000, [("mpr-14600f.ic32", 0xE860988A), ("mpr-14602.ic30", 0x64524E4D),
                ("mpr-14604.ic28", 0x5F8D5167), ("mpr-14606.ic26", 0x7047F437)]),
    (0x800000, [("mpr-14601f.ic31", 0xA2F3BB32), ("mpr-14603.ic29", 0xF6CE494B),
                ("mpr-14605.ic27", 0xAAF52697), ("mpr-14607.ic25", 0xB70B0735)]),
]
SIZE = 0x200000  # every graphics chip is this big


def build(files):
    def chip(name, crc):
        return build_rom.checked(files, name, SIZE, crc)

    tiles = bytearray(SIZE * 2)
    tiles[0::2] = chip(*TILES[0])
    tiles[1::2] = chip(*TILES[1])

    # four chips take turns, two bytes each, in groups of eight bytes
    sprites = bytearray(SIZE * 8)
    for base, chips in SPRITES:
        for lane, (name, crc) in enumerate(chips):
            data = chip(name, crc)
            end = base + SIZE * 4
            sprites[base + lane * 2:end:8] = data[0::2]
            sprites[base + lane * 2 + 1:end:8] = data[1::2]
    return bytes(tiles), bytes(sprites)


def main():
    # RecompLauncher builds in its own data folder; with ARABFGT_WORKDIR unset nothing changes
    folder = Path(os.environ.get("ARABFGT_WORKDIR") or Path(__file__).resolve().parent)
    tiles, sprites = build(build_rom.read_zips(folder))
    (folder / "tiles.bin").write_bytes(tiles)
    (folder / "sprites.bin").write_bytes(sprites)
    print("Wrote tiles.bin and sprites.bin")


if __name__ == "__main__":
    main()
