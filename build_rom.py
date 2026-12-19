#!/usr/bin/env python3
"""Build Arabian Fight's main CPU program from your own MAME ROM set.

Put this file in a folder with arabfgt.zip, then run:  py build_rom.py
It writes maincpu.bin. Keep that file to yourself: it is the game's code.
"""
import os
import sys
import zipfile
import zlib
from pathlib import Path

# Layout and checksums from MAME's src/mame/sega/segas32.cpp
VERSIONS = {
    "epr-14609.ic8": ("World", 0x6A43C7FB),
    "epr-14608.ic8": ("US", 0xCD5EFBA9),
    "epr-14597.ic8": ("Japan", 0x7A6FE222),
}
EVEN = ("epr-14592.ic18", 0xF7DFF316)
ODD = ("epr-14591.ic9", 0xBBD940FB)


def read_zips(folder):
    """Return {file name: contents} for every file in the arabfgt zips."""
    files = {}
    for path in sorted(folder.glob("arabfgt*.zip")):
        with zipfile.ZipFile(path) as archive:
            for info in archive.infolist():
                files[Path(info.filename).name.lower()] = archive.read(info)
    return files


def checked(files, name, size, crc):
    data = files.get(name)
    if data is None:
        sys.exit(f"Missing file in your zip: {name}")
    if len(data) != size or zlib.crc32(data) != crc:
        sys.exit(f"{name} does not match MAME's copy (bad or different dump).")
    return data


def build(files):
    found = [name for name in VERSIONS if name in files]
    if not found:
        sys.exit("No Arabian Fight program found. Is arabfgt.zip in this folder?")
    version, crc = VERSIONS[found[0]]
    boot = checked(files, found[0], 0x20000, crc)
    even = checked(files, EVEN[0], 0x40000, EVEN[1])
    odd = checked(files, ODD[0], 0x40000, ODD[1])

    data = bytearray(0x80000)
    data[0::2] = even
    data[1::2] = odd
    return version, bytes(boot * 8 + data * 2)


def main():
    # RecompLauncher builds in its own data folder; with ARABFGT_WORKDIR unset nothing changes
    folder = Path(os.environ.get("ARABFGT_WORKDIR") or Path(__file__).resolve().parent)
    version, image = build(read_zips(folder))
    (folder / "maincpu.bin").write_bytes(image)
    # The CPU starts at address FFFFF0, which is offset 0FFFF0 in this file.
    start = image[0x0FFFF0:0x100000].hex(" ")
    print(f"{version} version OK. Wrote maincpu.bin ({len(image)} bytes).")
    print(f"Bytes at the CPU start address: {start}")


if __name__ == "__main__":
    main()
