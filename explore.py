#!/usr/bin/env python3
"""Follow Arabian Fight's code from the CPU start address and write it out.

Needs maincpu.bin and disassembler.py in the same folder. Uses seeds.txt too,
if present. Run:  py explore.py
Writes code.txt (the instructions) and unresolved.txt (where it got stuck).
Keep code.txt to yourself: it is the game's code.
"""
import os
import re
from collections import Counter
from pathlib import Path

import disassembler

START = 0xFFFFF0
# The startup code loads this address into SBR, where the CPU's vector table is
VECTOR_TABLE = 0xFFF000
# An address pushed on the stack, to be "returned" to by the next instruction
PUSHED = re.compile(r"movea\.b\s+([0-9A-F]+), \[-SP\]$")


class Rom:
    """The program ROM as the CPU sees it: at 000000 and again at F00000."""

    def __init__(self, data):
        self.data = data

    def offset(self, address):
        address &= 0xFFFFFF
        if address < 0x200000:
            return address
        if address >= 0xF00000:
            return address - 0xF00000
        return None  # RAM or hardware

    def r8(self, address):
        offset = self.offset(address)
        return 0xFF if offset is None else self.data[offset]

    def r16(self, address):
        return self.r8(address) | self.r8(address + 1) << 8

    def r32(self, address):
        return self.r16(address) | self.r16(address + 2) << 16


def canonical(address):
    """One address for each ROM byte. The 128K boot chip repeats through
    000000-0FFFFF and F00000-FFFFFF; call all of those FE0000-FFFFFF."""
    address &= 0xFFFFFF
    if address < 0x100000 or address >= 0xF00000:
        return 0xFE0000 | (address & 0x1FFFF)
    return address


# "jmp BASE[PC](R0)" or "jsr BASE(R0)": a jump into a table at BASE
INTO_TABLE = re.compile(r"(?:jmp|jsr)\s+([0-9A-F]+)(?:\[PC\])?\(R\d+\)$")


def branch_table(rom, ins):
    """Entries of a table of 3-byte branches (opcode 7A), or an empty list."""
    match = INTO_TABLE.match(ins.text)
    if not match:
        return []
    base = int(match.group(1), 16)
    entries = []
    while len(entries) < 256:
        entry = base + 3 * len(entries)
        if rom.offset(entry) is None or rom.r8(entry) != 0x7A:
            break
        entries.append(entry)
    return entries


def vectors(rom):
    """Addresses in the vector table that point into the program ROM."""
    found = set()
    for number in range(256):
        value = rom.r32(VECTOR_TABLE + number * 4)
        address = value & 0xFFFFFF
        if value not in (0, 0xFFFFFFFF) and rom.offset(address) is not None:
            found.add(canonical(address))
    return sorted(found)


def explore(rom, seeds, known=()):
    """Return ({address: instruction}, [(address, reason)])."""
    code, problems = {}, []
    queue = [(seed, None) for seed in seeds]
    while queue:
        address, previous = queue.pop()
        if rom.offset(address) is not None:
            address = canonical(address)
        address &= 0xFFFFFF
        if address in code or address in known:
            continue
        if rom.offset(address) is None:
            problems.append((address, "code outside ROM"))
            continue
        try:
            ins = disassembler.decode(rom, address)
        except Exception as error:  # report it and carry on
            problems.append((address, f"decoder error: {error!r}"))
            continue
        if ins.flow == "invalid" or ins.length <= 0:
            problems.append((address, "invalid instruction"))
            continue
        code[address] = ins

        if ins.text.startswith("retis") and previous is not None:
            pushed = PUSHED.match(previous.text)
            if pushed:
                queue.append((int(pushed.group(1), 16), None))
        if ins.flow in ("jump", "branch", "call"):
            target = ins.target
            pointer = ins.target_pointer
            if target is None and pointer is not None and rom.offset(pointer) is not None:
                target = rom.r32(pointer)
            table = branch_table(rom, ins) if target is None else []
            if table:
                queue += [(entry, None) for entry in table]
            elif target is None:
                problems.append((address, f"unknown target: {ins.text}"))
            elif target is not None:
                queue.append((target, None))
        if ins.flow not in ("jump", "return"):
            queue.append((address + ins.length, ins))
    return code, sorted(set(problems))


# an object keeps the address of its routine at 16[Rn]: "mov.w #FE73F5, 16[R24]"
STORED = re.compile(r"(?:mov\.w\s+#|movea\.\w\s+)([0-9A-F]+), 16\[R\d+\]$")


def stored_routines(rom, code):
    """Routine addresses that the found code stores into objects."""
    found = set()
    for ins in code.values():
        match = STORED.match(ins.text)
        if match and rom.offset(int(match.group(1), 16)) is not None:
            found.add(canonical(int(match.group(1), 16)))
    return found


def pointer(rom, offset):
    """The routine address held in 4 ROM bytes, or None if they don't look like one."""
    value = int.from_bytes(rom.data[offset:offset + 4], "little")
    if len(rom.data[offset:offset + 4]) == 4 and 0xF00000 <= value <= 0xFFFFFF:
        return canonical(value)
    return None


def table_neighbours(rom, anchors):
    """Lists of routine addresses (4 bytes each) that hold one we know is code:
    the other entries in them."""
    found = set()
    # the top copy of the boot chip, then the data chips
    for first, last in ((0x0E0000, 0x100000), (0x100000, 0x180000)):
        for offset in range(first, last - 3):
            if pointer(rom, offset) not in anchors:
                continue
            for step in (-4, 4):
                at = offset + step
                while first <= at < last and pointer(rom, at) is not None:
                    found.add(pointer(rom, at))
                    at += step
    return found


def explore_all(rom, trusted, table):
    """Explore from the trusted addresses, then try each vector table entry
    on its own and drop those that run into something that is not code."""
    good, rejected = list(trusted), []
    for entry in table:
        _, problems = explore(rom, [entry])
        bad = [a for a, reason in problems if not reason.startswith("unknown target")]
        if bad:
            rejected.append((entry, min(bad)))
        else:
            good.append(entry)
    code, problems = explore(rom, good)

    tried = set()
    while True:
        anchors = {canonical(a) for a in trusted} | tried
        candidates = stored_routines(rom, code) | table_neighbours(rom, anchors)
        new = sorted(candidates - tried - set(code))
        if not new:
            return code, problems, rejected
        tried.update(new)
        for entry in new:
            _, bad = explore(rom, [entry], known=code)
            if all(reason.startswith("unknown target") for _, reason in bad):
                good.append(entry)
        code, problems = explore(rom, good)


def context(rom, code, problems, before=8, after=32):
    """For each unknown target: the instructions leading to it, and the bytes
    that follow it, which may be a jump table."""
    order = sorted(code)
    lines = []
    for address, reason in problems:
        if not reason.startswith("unknown target"):
            continue
        at = order.index(address)
        lines.append(f"--- {address:06X}")
        lines += [f"{a:06X}: {code[a].text}" for a in order[max(0, at - before):at + 1]]
        start = address + code[address].length
        lines.append("bytes after: " + " ".join(f"{rom.r8(start + i):02x}" for i in range(after)))
    return lines


def read_seeds(path):
    """Addresses from the recording, plus any boot.exe found missing (more_seeds.txt)."""
    extra = path.with_name("more_seeds.txt")
    more = []
    if path.name != extra.name and extra.exists():
        more = read_seeds(extra)
    if not path.exists():
        return more
    # PowerShell's ">" writes UTF-16, so accept that as well
    raw = path.read_bytes()
    text = raw.decode("utf-16" if raw[:2] in (b"\xff\xfe", b"\xfe\xff") else "utf-8")
    return more + [int(line.split()[0], 16) for line in text.splitlines() if line.strip()]


def main():
    # RecompLauncher builds in its own data folder; with ARABFGT_WORKDIR unset nothing changes
    folder = Path(os.environ.get("ARABFGT_WORKDIR") or Path(__file__).resolve().parent)
    image = folder / "maincpu.bin"
    if not image.exists():
        raise SystemExit("maincpu.bin not found. Run build_rom.py first.")
    data = image.read_bytes()
    if len(data) != 0x200000:
        raise SystemExit("maincpu.bin is the wrong size. Run build_rom.py again.")
    seeds = read_seeds(folder / "seeds.txt")
    rom = Rom(data)
    table = vectors(rom)
    first, first_problems = explore(rom, [START] + seeds)
    code, problems, rejected = explore_all(rom, [START] + seeds, table)
    with open(folder / "rejected.txt", "w") as out:
        for entry, bad in rejected:
            out.write(f"entry {entry:06X} ran into bad code at {bad:06X}\n")

    with open(folder / "code.txt", "w") as out:
        for address in sorted(code):
            out.write(f"{address:06X}: {code[address].text}\n")
    with open(folder / "unresolved.txt", "w") as out:
        for address, reason in sorted(problems):
            out.write(f"{address:06X}: {reason}\n")

    with open(folder / "context.txt", "w") as out:
        out.writelines(line + "\n" for line in context(rom, code, problems))

    kinds = Counter(reason.split(":")[0] for _, reason in problems)
    print(f"Seeds from your recording: {len(seeds)}")
    print(f"Addresses from the vector table: {len(table)}")
    print(f"Vector entries rejected: {len(rejected)}")
    print(f"Found without the vector table: {len(first)} instructions, "
          f"{len(first_problems)} stuck")
    print(f"Instructions found: {len(code)}")
    print(f"Code bytes: {sum(i.length for i in code.values())}")
    print(f"Places it got stuck: {len(problems)}")
    for kind, count in kinds.most_common():
        print(f"  {kind}: {count}")


if __name__ == "__main__":
    main()
