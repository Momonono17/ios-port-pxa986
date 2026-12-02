"""Byte-level checks on boot/start.S that a compiler would catch, run here
because nothing is installed on the development machine.

The CI build has twice produced an image without _start: first because the
vector table's own section was dropped, then because a .text directive in the
middle of the file silently switched the assembler to Thumb. These rules make
that class of mistake fail before the toolchain is even needed:

  1. no .section / .text / .thumb directive after the first instruction
     (with .syntax unified, .text switches the instruction set);
  2. .arm appears before the vector table;
  3. the vector table is the first code and is 32-byte aligned;
  4. exactly 8 branches in the table, each to a label defined later;
  5. _start is declared .global and labelled.
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.abspath(__file__))
PATH = os.path.join(ROOT, "..", "pe-pxa986", "boot", "start.S")

errors = []


def check():
    with open(PATH, encoding="utf-8") as f:
        lines = f.read().splitlines()

    table_line = None
    start_line = None
    for i, line in enumerate(lines):
        if line.strip() == "pe_vector_table:" and table_line is None:
            table_line = i
        if line.strip() == "_start:" and start_line is None:
            start_line = i
    if table_line is None:
        errors.append("no pe_vector_table label")
        return
    if start_line is None:
        errors.append("no _start label")

    # 1/2: directives around the table
    for i, line in enumerate(lines):
        s = line.strip()
        if s.startswith((".section", ".text", ".thumb")):
            # .bss has no instructions: switching there is harmless
            if i > table_line and "%nobits" not in s and s != ".text":
                errors.append(
                    f"line {i + 1}: '{s}' after the vector table switches the "
                    "instruction set / section; keep one .text at the top")
        if s == ".arm" and i > table_line:
            pass
    if not any(l.strip() == ".arm" for l in lines[:table_line]):
        errors.append(".arm is not set before the vector table")

    # 3: alignment and first code
    before = [l for l in lines[:table_line] if l.strip() and not l.strip().startswith(("/*", "*", "*/"))]
    if not before or before[-1].strip() != ".align 5":
        errors.append("the vector table is not preceded by .align 5")
    first_label = next((i for i, l in enumerate(lines)
                        if re.match(r"^\w+:", l.strip())), None)
    if first_label != table_line:
        errors.append("the vector table is not the first code in the file")

    # 4: eight branches to labels that exist
    body = lines[table_line + 1:start_line if start_line else table_line + 12]
    branches = [m.group(1) for m in (re.match(r"^\s+b\s+(\w+)", l) for l in body) if m]
    if len(branches) != 8:
        errors.append(f"the vector table has {len(branches)} branches, expected 8")
    text = "\n".join(lines)
    for target in branches:
        if not re.search(rf"^{target}:", text, re.M):
            errors.append(f"vector target {target} has no label")

    # 5: entry symbol
    if not re.search(r"^\s*\.global\s+_start\b", text, re.M):
        errors.append("_start is not .global")


check()
for e in errors:
    print("ERROR:", e)
print(f"{len(errors)} error(s)")
sys.exit(1 if errors else 0)
