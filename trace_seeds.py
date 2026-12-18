#!/usr/bin/env python3
"""Turn a MAME V60 trace into seed addresses for a static recompiler.

Usage: python trace_seeds.py boot.tr [more.tr ...] > seeds.txt
Output: one line per executed address, "ADDRESS KIND", where KIND is
"target" (reached by jmp/jsr/bsr) or "code".
"""
import re
import sys

LINE = re.compile(r"^\s*([0-9A-Fa-f]{6,8}):\s+(\S+)")
TRANSFERS = {"jmp", "jsr", "bsr"}


def collect(lines, seen, targets):
    previous = None
    for line in lines:
        match = LINE.match(line)
        if not match:
            previous = None  # interrupt or loop marker: flow is broken
            continue
        address = int(match.group(1), 16) & 0xFFFFFF  # 24-bit bus
        seen.add(address)
        if previous in TRANSFERS:
            targets.add(address)
        previous = match.group(2).lower().split(".")[0]


def main(paths):
    if not paths:
        sys.exit(__doc__)
    seen, targets = set(), set()
    for path in paths:
        with open(path, errors="replace") as handle:
            collect(handle, seen, targets)
    if not seen:
        sys.exit("No instructions found. Is this a MAME debugger trace?")
    for address in sorted(seen):
        print(f"{address:06X} {'target' if address in targets else 'code'}")
    print(f"{len(seen)} addresses, {len(targets)} jump targets", file=sys.stderr)


if __name__ == "__main__":
    main(sys.argv[1:])
