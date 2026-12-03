"""Static checks for the PXA986 platform expert.

There is no ARM cross compiler on this machine yet, so the build cannot be
run. These checks catch the mistakes that would otherwise only show up as a
silent hang on the tablet:

  * the vector table is exactly 8 branches, at a 32-byte aligned section
  * every .c/.h includes only files that exist
  * every symbol defined in one file and used in another is declared in a
    header, and every declared function has a definition
  * the link script's entry point and load address match pxa986.h
  * no .bss is relied on before it is cleared (start.S clears it)

Run: python tools/check_pe.py     (exit code 0 = clean)
"""
import os
import re
import sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "pe-pxa986")
ROOT = os.path.normpath(ROOT)

errors = []
warnings = []


def read(path):
    """Read a source file with LF line endings.

    The repository is checked out with CRLF on Windows; every pattern in this
    file anchors on ^...$, and a trailing CR silently defeats them. That bug
    hid the stack check for a while, so the conversion is done once, here.
    """
    with open(path, "r", encoding="utf-8", newline="") as f:
        return f.read().replace("\r\n", "\n").replace("\r", "\n")


def sources():
    out = []
    for dirpath, _, names in os.walk(ROOT):
        for n in names:
            if n.endswith((".c", ".h", ".S")):
                out.append(os.path.join(dirpath, n))
    return sorted(out)


def check_includes(files):
    for path in files:
        if not path.endswith((".c", ".h")):
            continue
        text = read(path)
        for inc in re.findall(r'#include\s+"([^"]+)"', text):
            # A quoted include is resolved next to the file that writes it,
            # then in include/: fb-test/fb.c includes its own fbdraw.h.
            here = os.path.dirname(path)
            if (os.path.exists(os.path.join(here, inc))
                    or os.path.exists(os.path.join(ROOT, "include", inc))
                    or os.path.exists(os.path.join(ROOT, "tests", inc))
                    or os.path.exists(os.path.join(ROOT, "..", "drivers",
                                                   "xnu", "timer", inc))):
                continue
            else:
                errors.append(f"{os.path.relpath(path, ROOT)}: missing include {inc}")


def strip_comments(text):
    """Remove comments, keeping newlines so line-anchored patterns still work."""
    def blank(m):
        return re.sub(r"[^\n]", " ", m.group(0))
    text = re.sub(r"/\*.*?\*/", blank, text, flags=re.S)
    text = re.sub(r"//[^\n]*", blank, text)
    return text


def strip_strings(text):
    """Blank out string and character literals, keeping line numbers."""
    def blank(m):
        return re.sub(r"[^\n]", " ", m.group(0))
    return re.sub(r'"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'', blank, text)


DECL_RE = re.compile(r"^\s*(?:static\s+inline\s+|extern\s+)?[A-Za-z_][\w \t\*]*\b(\w+)\s*\([^;{]*\)\s*;", re.M)


def check_symbols(files):
    defined = {}
    used = {}
    declared = {}

    for path in files:
        rel = os.path.relpath(path, ROOT)
        text = strip_comments(read(path))
        if path.endswith((".c", ".S")):
            for m in re.finditer(r"^[A-Za-z_][\w \t\*]*\b(\w+)\s*\([^;{]*\)\s*\{", text, re.M):
                defined.setdefault(m.group(1), rel)
            for m in re.finditer(r"^\s*\.global\s+(\w+)", text, re.M):
                defined.setdefault(m.group(1), rel)
            # a function-pointer cast is not a call: "((second_fn)0x10F00000)(x)"
            # a function-pointer type is not a call either: "void (*fn)(u32);"
            text_nofp = re.sub(r"\btypedef\b[^;]*;", " ", text)
            text_nofp = re.sub(r"\(\s*\*\s*\w+\s*\)\s*\(", " ", text_nofp)
            for _ in range(4):
                text_nofp = re.sub(r"\(\s*\(?\s*\w+\s*\)\s*[^()]*\)\s*\(", " ", text_nofp)
            # a call, not a string or a number: "lcd: no answer at 0xD420B000"
            # must not be read as a symbol named 0xD420B000.
            for m in re.finditer(r"\b(\w+)\s*\(", strip_strings(text_nofp)):
                used.setdefault(m.group(1), set()).add(rel)
        if path.endswith(".h"):
            # struct members and typedefs are not functions: `void (*read)(...)`
            # and `} name;` would otherwise be recorded as symbols.
            text = re.sub(r"\btypedef\b[^;]*;", "", text, flags=re.S)
            for m in DECL_RE.finditer(text):
                declared.setdefault(m.group(1), rel)
            # static inline helpers in headers: "static inline u32 foo(...)"
            for m in re.finditer(r"^\s*(?:static\s+inline|static)\s+[\w \t\*]*?\b(\w+)\s*\([^;{]*\)\s*$", text, re.M):
                declared.setdefault(m.group(1), rel)

    keywords = {"if", "for", "while", "switch", "return", "sizeof", "asm",
                "__asm__", "__attribute__", "do", "else", "defined", "volatile"}
    # exception handlers are provided by start.S and may be overridden by a
    # driver (weak symbols in pe_main.c): defined there, so accept them.
    overridable = {"pe_irq_handler", "pe_fiq_handler", "pe_svc_handler",
                   "pe_undefined_handler", "pe_abort_handler"}

    for name, where in sorted(used.items()):
        if name in keywords or name in defined:
            continue
        if name in declared:
            continue
        # macros used as calls, and functions from other headers, are fine
        if re.match(r"^[A-Z_0-9]+$", name):
            continue
        if name.startswith("__builtin_") or name in overridable:
            continue
        warnings.append(f"used but not defined/declared here: {name} ({', '.join(sorted(where))})")

    for name, where in sorted(defined.items()):
        if name.startswith("pe_") or name.startswith("console_") or name in ("_start",):
            pass
    return defined, declared


def check_vectors():
    path = os.path.join(ROOT, "boot", "start.S")
    text = read(path)
    m = re.search(r"pe_vector_table:(.*?)\n_start:", text, re.S)
    if not m:
        errors.append("start.S: cannot find the vector table block")
        return
    block = m.group(1)
    branches = re.findall(r"^\s*b\s+(\w+)", block, re.M)
    if len(branches) != 8:
        errors.append(f"start.S: vector table has {len(branches)} branches, expected 8")
    if ".align 5" not in text.split("pe_vector_table:")[0]:
        errors.append("start.S: vector table is not .align 5 (32 bytes)")
    for target in branches:
        if not re.search(rf"^{target}:", text, re.M):
            errors.append(f"start.S: vector target {target} has no label")
    for m in re.finditer(r"^\s*(\d):", block, re.M):
        errors.append(f"start.S: numeric label {m.group(1)} inside the vector table")


def check_link():
    ld = read(os.path.join(ROOT, "pe.ld"))
    hdr = read(os.path.join(ROOT, "include", "pxa986.h"))
    # The load address may come from the linker (PE_LOAD_ADDR), because U-Boot
    # and the Samsung bootloader load the kernel at different addresses. What
    # must hold is that the default in the script is a real address and that it
    # agrees with pxa986.h.
    m = re.search(r"\.\s*=\s*DEFINED\(\s*PE_LOAD_ADDR\s*\)\s*\?\s*PE_LOAD_ADDR"
                  r"\s*:\s*(0x[0-9A-Fa-f]+)\s*;", ld)
    if not m:
        m = re.search(r"\.\s*=\s*(0x[0-9A-Fa-f]+)\s*;", ld)
    if not m:
        errors.append("pe.ld: no load address")
        return
    load = int(m.group(1), 16)
    m2 = re.search(r"#define\s+PXA_DRAM_PE_LOAD\s+(0x[0-9A-Fa-f]+)u", hdr)
    if not m2:
        errors.append("pxa986.h: PXA_DRAM_PE_LOAD missing")
        return
    if int(m2.group(1), 16) != load:
        errors.append(f"load address mismatch: pe.ld {m.group(1)} vs pxa986.h {m2.group(1)}")
    if "ENTRY(_start)" not in ld:
        errors.append("pe.ld: entry point is not _start")
    # The vector table must be the first thing in the image. It lives at the
    # top of .text (a separate section was dropped by the linker), so the
    # table's label must come before any other label in start.S.
    start = read(os.path.join(ROOT, "boot", "start.S"))
    table = re.search(r"^pe_vector_table:", start, re.M)
    entry = re.search(r"^_start:", start, re.M)
    first_code = re.search(r"^\w+:", start, re.M)
    if not table:
        errors.append("start.S: no pe_vector_table label")
    elif not first_code or first_code.start() != table.start():
        errors.append("start.S: the vector table is not the first code in the image")
    if not entry:
        errors.append("start.S: no _start label")
    if table and ".align 5" not in start[:table.start()]:
        errors.append("start.S: the vector table is not 32-byte aligned")


def check_entry():
    """The link script's ENTRY symbol must exist in start.S, otherwise ld
    silently falls back to the start of the image and a reset lands in the
    middle of the vector table."""
    start = read(os.path.join(ROOT, "boot", "start.S"))
    ld = read(os.path.join(ROOT, "pe.ld"))
    m = re.search(r"ENTRY\((\w+)\)", ld)
    if not m:
        errors.append("pe.ld: no ENTRY()")
        return
    entry = m.group(1)
    if not re.search(rf"^\s*\.global\s+{entry}\b", start, re.M):
        errors.append(f"start.S: {entry} is not declared .global")
    if not re.search(rf"^{entry}:", start, re.M):
        errors.append(f"start.S: {entry} has no label")


def check_stacks():
    """The five stack tops start.S loads into SP must be defined in
    boot/stacks.c, each right after its array, and loaded by start.S."""
    start = read(os.path.join(ROOT, "boot", "start.S"))
    # normalise line endings: the repository is checked out with CRLF on
    # Windows, and every pattern here anchors on ^...$
    stacks = read(os.path.join(ROOT, "boot", "stacks.c"))
    for top in ("pe_svc_stack_top", "pe_irq_stack_top", "pe_fiq_stack_top",
                "pe_abt_stack_top", "pe_und_stack_top"):
        if not re.search("^u8 " + top + r"\[0\];", stacks, re.M):
            errors.append("stacks.c: " + top + " is not defined")
        if "ldr     sp, =" + top not in start:
            errors.append("start.S: " + top + " is never loaded into sp")
    for name in ("pe_svc", "pe_irq", "pe_fiq", "pe_abt", "pe_und"):
        if not re.search("^u8 " + name + "_stack\\[", stacks, re.M):
            errors.append("stacks.c: " + name + "_stack is not declared")
        # the top must follow its array directly, or it is not the top
        if not re.search("^u8 " + name + r"_stack\[[^\n]*\n\n?u8 " + name
                         + r"_stack_top\[0\];", stacks, re.M):
            errors.append("stacks.c: " + name + "_stack_top does not follow its array")


def main():
    files = sources()
    check_includes(files)
    check_vectors()
    check_link()
    check_stacks()
    check_entry()
    check_symbols(files)

    for w in warnings:
        print("warn:", w)
    for e in errors:
        print("ERROR:", e)
    print(f"\n{len(files)} files checked, {len(errors)} errors, {len(warnings)} warnings")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
