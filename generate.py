#!/usr/bin/env python3
"""Translate the code explore.py finds into C, in the folder "generated".

Run:  py generate.py   (then build.bat to check that the C compiles)
The C files are the game's code in another form: keep them to yourself.
"""
import os
from collections import Counter
from pathlib import Path

import explore
from v60 import codegen, emit_c, lift

PER_FILE = 1000  # instructions in each C file


def canon(address):
    address &= 0xFFFFFF
    if address < 0x100000 or address >= 0xF00000:
        return 0xFE0000 | (address & 0x1FFFF)
    return address


def go(target):
    return f"cpu.pc = 0x{canon(target):06X}u; break;"


def go_computed(expression):
    return f"cpu.pc = game_canon({expression}); break;"


def translate(rom, ins):
    """(C lines, True if execution can continue with the next instruction)."""
    name = ins.mnemonic
    following = ins.address + ins.length

    lifter = lift.Lifter(rom)
    if lift.lift_data(lifter, ins):
        printer = emit_c.Printer()
        return [printer.statement(s) for s in lifter.statements], True

    block = codegen.Block(rom)

    def destination():
        """Where a jmp, jsr or call goes."""
        operand = ins.operands[0]
        location = block.address_of(operand, 0, "target")
        if location.register is not None:
            raise codegen.Unsupported(f"{name} to a register")
        return location.address

    if name == "br":
        return [go(ins.target)], False
    if name in codegen.CONDITIONS:
        return [f"if ({codegen.CONDITIONS[name]}) {{ {go(ins.target)} }}"], True
    if name in codegen.DECREMENT_CONDITIONS or name == "tb":
        counter = codegen.reg(ins.operands[0].reg)
        if name == "tb":
            return [f"if ({counter} == 0) {{ {go(ins.target)} }}"], True
        extra = codegen.DECREMENT_CONDITIONS[name]
        test = f"{counter} != 0" + (f" && {extra}" if extra else "")
        return [f"{counter} -= 1;", f"if ({test}) {{ {go(ins.target)} }}"], True
    if name == "bsr":
        return [f"push32(0x{canon(following):06X}u);", go(ins.target)], False
    if name in ("jmp", "jsr"):
        where = destination()
        push = [f"push32(0x{canon(following):06X}u);"] if name == "jsr" else []
        return block.lines + push + [go_computed(where)], False
    if name == "rsr":
        return [go_computed("pop32()")], False
    if name in ("retis", "retiu"):
        size = block.read_value(ins.operands[0], 1, "frame")
        return block.lines + [
            "cpu.pc = game_canon(pop32());",
            "{ const uint32_t psw = pop32();",
            f"  SP += {size};",
            "  v60_write_psw(psw); }",
            "break;"], False
    if name == "call":  # as MAME's opCALL
        entry = destination()
        arguments = block.address_of(ins.operands[1], 2, "arguments")
        if arguments.register is not None:
            raise codegen.Unsupported("call with a register argument list")
        return block.lines + [
            "push32(AP);",
            f"AP = {arguments.address};",
            f"push32(0x{canon(following):06X}u);",
            go_computed(entry)], False
    if name == "ret":  # as MAME's opRET
        size = block.read_value(ins.operands[0], 2, "frame")
        return block.lines + [
            "cpu.pc = game_canon(pop32());",
            "AP = pop32();",
            f"SP += {size};",
            "break;"], False
    if name == "prepare":  # as MAME's opPREPARE
        size = block.read_value(ins.operands[0], 2, "frame")
        return block.lines + ["push32(FP);", "FP = SP;", f"SP -= {size};"], True
    if name == "dispose":
        return ["SP = FP;", "FP = pop32();"], True
    if name == "cmpc.h":
        first, length1, second, length2 = ins.operands
        a = block.address_of(first, 0, "first")
        b = block.address_of(second, 0, "second")
        if a.register is not None or b.register is not None:
            raise codegen.Unsupported("cmpc.h on a register")

        def length(operand):
            return codegen.reg(operand.reg) if operand.mode != "immediate" else f"{operand.value}u"

        return block.lines + [f"v60_compare_half({a.address}, {length(length1)}, "
                              f"{b.address}, {length(length2)});"], True
    raise codegen.Unsupported(name)


def every_address(rom, code):
    """Add an instruction for every address of the boot chip, so that no jump into it can be missed.
    Most of the extra ones are never run. Returns the new dictionary."""
    full = dict(code)
    for address in range(0xFE0000, 0x1000000):
        if address in full:
            continue
        try:
            ins = explore.disassembler.decode(rom, address)
        except Exception:
            continue
        if ins.flow != "invalid" and ins.length > 0:
            full[address] = ins
    return full


def write_c(folder, rom, code):
    """Write the C files. Returns {reason: count} for untranslated instructions."""
    folder.mkdir(exist_ok=True)
    for old in folder.glob("*.[ch]"):
        old.unlink()
    failures = Counter()
    order = sorted(code)
    chunks = [order[i:i + PER_FILE] for i in range(0, len(order), PER_FILE)]

    (folder / "game.h").write_text('''#ifndef GAME_H
#define GAME_H
#include "v60/registers.h"
#include "v60/ops.h"
#include "v60/arith.h"
#include "boot.h"

void v60_compare_half(uint32_t first, uint32_t length1, uint32_t second, uint32_t length2);

/* One address for each byte of the boot chip, which repeats in memory */
static inline uint32_t game_canon(uint32_t address)
{
    address &= 0xffffffu;
    if (address < 0x100000u || address >= 0xf00000u)
        return 0xfe0000u | (address & 0x1ffffu);
    return address;
}

void game_step(void);
''' + "".join(f"int run_{n:02}(void);\n" for n in range(len(chunks))) + "#endif\n")

    for number, chunk in enumerate(chunks):
        out = ['#include "game.h"', "", f"int run_{number:02}(void)", "{",
               "    int ran = 0;", "    for (;;) switch (cpu.pc)", "    {"]
        for position, address in enumerate(chunk):
            ins = code[address]
            try:
                lines, continues = translate(rom, ins)
            except Exception as problem:  # count it and carry on
                failures[f"{ins.mnemonic}: {problem}"] += 1
                lines, continues = [f"v60_unknown_jump(0x{address:06X}u, 0x{address:06X}u);",
                                    "return 1;"], False
            out.append(f"    case 0x{address:06X}u: /* {ins.text} */")
            out.append("    {")
            out.append("        ran = 1;")
            out.append(f"        if (game_tick(0x{address:06X}u)) break;")
            out += [f"        {line}" for line in lines]
            out.append("    }")
            if continues:
                following = canon(address + ins.length)
                if position + 1 < len(chunk) and chunk[position + 1] == following:
                    out.append("    /* fall through */")
                else:
                    out.append(f"    {go(following)}")
        out += ["    default:", "        return ran;", "    }", "}", ""]
        (folder / f"game_{number:02}.c").write_text("\n".join(out))

    main = ['#include "game.h"', "", "/* Run from cpu.pc until it leaves one file's range of addresses */",
            "void game_step(void)", "{", "    cpu.pc = game_canon(cpu.pc);"]
    for number, chunk in enumerate(chunks):
        main.append(f"    if (cpu.pc <= 0x{chunk[-1]:06X}u) {{ if (!run_{number:02}()) "
                    f"v60_unknown_jump(cpu.pc, 0); return; }}")
    main += ["    v60_unknown_jump(cpu.pc, 0);", "}", ""]
    (folder / "game_main.c").write_text("\n".join(main))
    return failures


def main():
    # RecompLauncher builds in its own data folder; with ARABFGT_WORKDIR unset nothing changes
    folder = Path(os.environ.get("ARABFGT_WORKDIR") or Path(__file__).resolve().parent)
    image = folder / "maincpu.bin"
    if not image.exists():
        raise SystemExit("maincpu.bin not found. Run build_rom.py first.")
    rom = explore.Rom(image.read_bytes())
    seeds = explore.read_seeds(folder / "seeds.txt")
    code, _, _ = explore.explore_all(rom, [explore.START] + seeds, explore.vectors(rom))
    full = every_address(rom, code)
    failures = write_c(folder / "generated", rom, full)
    print(f"Instructions found by following the code: {len(code)}")
    print(f"Translated, including every other address: {len(full) - sum(failures.values())}")


if __name__ == "__main__":
    main()
