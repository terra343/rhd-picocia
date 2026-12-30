#!/usr/bin/env python3
"""Stop the build if the image or its sources hold dead code, diagnostics or story-telling comments.

usage: check_image.py --src firmware/src --include firmware/include --map picocia_ls.elf.map --elf picocia_ls.elf \
           --nm arm-none-eabi-nm --console 0|1|2

It runs after every link, so an image that breaks the rule is never made.  It finds:
  - macros, functions, struct fields and enum values that nothing uses, and fields that are only written;
  - inline assembly's unused operands, unused labels, and instructions that nothing can reach;
  - our own functions and data that the linker threw away;
  - build switches other than the console's and the host tests';
  - printing, stdio and the console's own state in an image without a console;
  - comments that name a reference, a test, a tool, an issue or a date, or that take up too much of the source.
It cannot tell that code the compiler keeps never runs.
Exit 0: clean.  1: one or more faults, each printed.
"""
import argparse
import pathlib
import re
import subprocess
import sys

# Conditions a source file may test.  Anything else is a switch that chooses between two versions of the code.
SWITCHES = {"LS_HOST_BOOT", "__clang__", "LS_HOST", "LS_USB_CONSOLE", "LS_USB_RESET", "PICO_RP2350", "__ARM_ARCH_8M_MAIN__", "defined"}
# What an image without a console may not hold.
CONSOLE_SYMBOLS = re.compile(
    r"^(ls_con|print_banner|_?printf|__wrap_\w*(printf|puts|putchar)|v?s?n?printf\w*|puts|putchar|stdio_\w+|"
    r"alarm_pool_\w+|tud_\w+|usbd_\w+|weak_raw_\w+)$")
CONSOLE_STRINGS = (b"VERDICT", b"BOOT STOPPED", b"sample faults", b"=== PicoCIA")
# Comments: what they may not name, and how much of the source they may be.
NAMES = re.compile(
    r"\bvice\b|\blorenz\b|\bciagnostics\b|\bredip\b|\bmister\b|\bx64sc\b|\bdiagnostic rom\b|\bPCT\d|\bPIN\d\d|\bTEST\d|"
    r"\bTBK|\bDDK|\bemulator\b|\brc[23]\b|\bpython\b|\w+\.py\b|(?<!\w)#\d+|\bissue\b|\b20[12]\d-\d\d|\bTODO\b|\bFIXME\b",
    re.I)
COMMENT_SHARE = 0.065  # of all the characters in the sources, licence headers aside
COMMENT_LINES = 4     # the longest comment

# Fields that no source line reads, each with what does.
FIELDS = {
    "gap0": "the words before a table that the DMA needs on a 1 KB boundary",
    "jmp": "the serial lists: the DMA reads them by address",
}

faults = []


def fault(where, what):
    faults.append(f"{where}: {what}")


def split(text):
    """The text with comments blanked, and the comments as (line, text)."""
    out, comments, i = [], [], 0
    token = re.compile(r'"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'|//[^\n]*|/\*.*?\*/', re.S)
    for m in token.finditer(text):
        out.append(text[i:m.start()])
        s = m.group()
        if s.startswith("/"):
            comments.append((text.count("\n", 0, m.start()) + 1, s))
            out.append(re.sub(r"[^\n]", " ", s))
        else:
            out.append(s)
        i = m.end()
    out.append(text[i:])
    return "".join(out), comments


def pio_text(text):
    """A PIO source with its `;` comments written as C's, outside its C block."""
    out, c_block = [], False
    for ln in text.split("\n"):
        c_block = c_block or "%{" in ln
        out.append(ln if c_block else ln.replace(";", "//", 1))
        c_block = c_block and "%}" not in ln
    return "\n".join(out)


def line_of(text, pos):
    return text.count("\n", 0, pos) + 1


def check_comments(files):
    total = size = 0
    for path, text, _, comments in files:
        size += len(text)
        merged = []
        for ln, c in comments:
            alone = text.split("\n")[ln - 1].lstrip().startswith((c[:2], ";"))
            if c.startswith("//") and alone and merged and merged[-1][2] == ln - 1:
                merged[-1] = (merged[-1][0], merged[-1][1] + "\n" + c, ln)
            else:
                merged.append((ln, c, ln + c.count("\n") if alone else -1))

        for ln, c, end in merged:
            if "Copyright" in c or path.suffix == ".ld":
                continue
            total += len(c)
            m = NAMES.search(c)
            if m:
                fault(f"{path.name}:{ln}", f"a comment names '{m.group()}'")
            if c.count("\n") + 1 > COMMENT_LINES:
                fault(f"{path.name}:{ln}", f"a comment of {c.count(chr(10)) + 1} lines (at most {COMMENT_LINES})")
    if total > COMMENT_SHARE * size:
        fault("comments", f"{total} characters, {100 * total / size:.1f}% of the sources (at most {100 * COMMENT_SHARE:.0f}%)")
    return total, size


def check_switches(files):
    for path, _, code, _ in files:
        guard = re.search(r"^#ifndef (\w+)\n#define \1\b", code, re.M)
        for m in re.finditer(r"^[ \t]*#[ \t]*(?:if|ifdef|ifndef|elif)\b((?:\\\n|[^\n])*)", code, re.M):
            body = code[m.end():].split("#endif", 1)[0].replace("\\\n", " ")
            if "#error" in body and not re.sub(r"(?m)^[ \t]*#[ \t]*(error|elif|else)\b.*$", "", body).strip():
                continue  # a check that stops the build, not a choice
            for word in sorted(set(re.findall(r"[A-Za-z_]\w*", m.group(1)))):
                if word in SWITCHES or (guard and word == guard.group(1)):
                    continue
                fault(f"{path.name}:{line_of(code, m.start())}", f"a build switch, {word}")


def check_names(files, cmake):
    """Macros, functions, fields and enum values that appear once only, and fields that are never read."""
    everything = "\n".join(code for _, _, code, _ in files)
    count = {}
    for w in re.findall(r"[A-Za-z_]\w*", everything):
        count[w] = count.get(w, 0) + 1
    for path, _, code, _ in files:
        if path.suffix == ".ld":
            continue
        for m in re.finditer(r"^[ \t]*#[ \t]*define[ \t]+(\w+)", code, re.M):
            name = m.group(1)
            guard = re.search(rf"#ifndef {name}\b", code)
            uses = count[name] - len(re.findall(rf"^[ \t]*#[ \t]*(?:define|undef)[ \t]+{name}\b", everything, re.M))
            if uses == 0 or (guard and uses == 1 and not re.search(rf"#ifndef {name}\s*\n\s*#define {name}[ \t]*\n", code)):
                fault(f"{path.name}:{line_of(code, m.start())}", f"nothing uses the macro {name}")
        if path.suffix == ".pio":
            continue
        for m in re.finditer(r"\benum\b[^{;]*\{([^}]*)\}", code):
            for name in re.findall(r"(?:^|,)\s*([A-Za-z_]\w*)", m.group(1)):
                if count[name] == 1:
                    fault(f"{path.name}:{line_of(code, m.start())}", f"nothing uses the enum value {name}")
        for m in re.finditer(r"\b(?:struct|union)\b[^{;()=]*\{", code):
            depth, i = 1, m.end()
            while depth and i < len(code):
                depth += {"{": 1, "}": -1}.get(code[i], 0)
                i += 1
            body = re.sub(r"LS_CON\(([^)]*)\)", r"\1", code[m.end():i - 1])
            body = re.sub(r"\{[^{}]*\}", " ", body)
            for decl in body.split(";"):
                for part in decl.split(","):
                    f = re.search(r"([A-Za-z_]\w*)\s*(?:\[[^\]]*\]\s*)*$", part.strip())
                    if f is None or f.group(1) in ("pad", "union", "struct") or f.group(1) in FIELDS:
                        continue
                    name = f.group(1)
                    where = f"{path.name}:{line_of(code, m.start())}"
                    uses = re.findall(rf"(?:\.|->)\s*{name}\b\s*((?:\[[^\]]*\]\s*)*)([^\s\w][^\s\w]?)?", everything)
                    other = re.search(rf"offsetof\([^()]*(?:\([^()]*\))?[^()]*\b{name}\b", everything)
                    if not uses and not other:
                        if count[name] == 1:
                            fault(where, f"nothing uses the field {name}")
                    elif not other and all(u[1] == "=" for u in uses) and not re.search(
                            rf"&\s*[\w.>\[\]()*-]*(?:\.|->)\s*{name}\b", everything):
                        fault(where, f"the field {name} is written and never read")
        for m in re.finditer(r"^[A-Za-z_][\w \t*()\",.]*?\b(\w+)\([^;{}]*\)\s*\{", code, re.M):
            name = m.group(1)
            if count.get(name, 0) == 1 and name not in ("main", "hard_assertion_failure", "_exit"):
                if name not in cmake:
                    fault(f"{path.name}:{line_of(code, m.start())}", f"nothing uses the function {name}")


BRANCH_AWAY = re.compile(r"^(b|b\.w|b\.n|bx|tbb|tbh)\s")
BRANCH = re.compile(r"^(b(?!ic|fi|fc|kpt|lx?\b)\w*(?:\.[wn])?|cbn?z)\s")


def check_assembly(files):
    for path, _, code, _ in files:
        if path.suffix not in (".c", ".h"):
            continue
        for m in re.finditer(r"__asm(?:__)?\s*(?:volatile\s*)?(?:__volatile__\s*)?\(", code):
            depth, i, quoted = 1, m.end(), False
            while depth and i < len(code):
                ch = code[i]
                if quoted:
                    if ch == "\\":
                        i += 1
                    elif ch == '"':
                        quoted = False
                elif ch == '"':
                    quoted = True
                else:
                    depth += {"(": 1, ")": -1}.get(ch, 0)
                i += 1
            block = code[m.end():i - 1]
            where = f"{path.name}:{line_of(code, m.start())}"
            marks, plain = [], re.sub(r'"(?:\\.|[^"\\])*"', lambda q: "~" * len(q.group()), block)
            for k, ch in enumerate(plain):
                if ch == ":":
                    marks.append(k)
            text = block[:marks[0]] if marks else block
            asm = "".join(re.findall(r'"((?:\\.|[^"\\])*)"', re.sub(r"\b[A-Z_]\w*\b(?=[^\"]*(?:\"|$))", '"@"', text)))
            asm = asm.replace("\\n", "\n").replace("\\t", " ").replace("\\\\", "\\")
            for name in re.findall(r"\[(\w+)\]\s*\"", block[marks[0]:]) if marks else []:
                if not re.search(rf"%[a-zA-Z]?\[{name}\]", asm):
                    fault(where, f"the assembly never uses its operand {name}")
            lines = [ln.strip() for ln in re.split(r"[\n;]", asm) if ln.strip()]
            dead = None
            for k, ln in enumerate(lines):
                label = re.match(r"(\d+):", ln)
                if label:
                    n = label.group(1)
                    if not re.search(rf"\b{n}[fb]\b", asm):
                        fault(where, f"nothing uses the assembly's label {n}")
                    dead = None
                    ln = ln[label.end():].strip()
                elif re.match(r"[\w.\\@]+:", ln) or ln.startswith((".", "@")):
                    dead = None
                if not ln or ln.startswith((".", "@")) or re.match(r"[\w.\\@]+:", ln):
                    continue
                if dead:
                    fault(where, f"nothing can reach the assembly '{ln}' after '{dead}'")
                    dead = None
                it = re.match(r"it", lines[k - 1]) if k else None
                if not it and (BRANCH_AWAY.match(ln) or re.match(r"pop\s*\{[^}]*\bpc\b", ln)):
                    dead = ln


def check_link(map_file):
    text = pathlib.Path(map_file).read_text()
    if "Discarded input sections" not in text:
        fault("link", "the map lists no discarded sections: link with --gc-sections and a map")
        return
    part = text.split("Discarded input sections", 1)[1].split("Memory Configuration", 1)[0]
    for m in re.finditer(r"^ (\.\S+)\s+0x[0-9a-f]+\s+(0x[0-9a-f]+)\s+(\S*picocia_ls\.dir/src/\S+)", part, re.M):
        name, size, obj = m.group(1), int(m.group(2), 16), m.group(3)
        if size and not name.startswith((".debug", ".comment", ".ARM", ".group")):
            fault(pathlib.Path(obj).name, f"the linker threw away {name} ({size} bytes): nothing uses it")


def check_console(elf, nm, console):
    if console != 0:
        return
    out = subprocess.run([nm, elf], capture_output=True, text=True, check=True).stdout
    for ln in out.splitlines():
        name = ln.split()[-1]
        if CONSOLE_SYMBOLS.match(name):
            fault("image", f"holds {name}, which only a console needs")
    data = pathlib.Path(elf).read_bytes()
    for s in CONSOLE_STRINGS:
        if s in data:
            fault("image", f"holds the console's text '{s.decode()}'")


def main():
    ap = argparse.ArgumentParser(description="fail on dead code, diagnostics or story-telling comments")
    ap.add_argument("--src", required=True)
    ap.add_argument("--include", required=True)
    ap.add_argument("--map", required=True)
    ap.add_argument("--elf", required=True)
    ap.add_argument("--nm", required=True)
    ap.add_argument("--console", type=int, required=True)
    a = ap.parse_args()
    paths = sorted(p for d in (a.src, a.include) for p in pathlib.Path(d).rglob("*") if p.suffix in (".c", ".h", ".pio"))
    files = []
    for p in paths:
        text = p.read_text()
        code, comments = split(pio_text(text) if p.suffix == ".pio" else text)
        files.append((p, text, code, comments))
    cmake = (pathlib.Path(a.src).parent / "CMakeLists.txt").read_text()
    total, size = check_comments(files)
    check_switches(files)
    check_names(files, cmake)
    check_assembly(files)
    check_link(a.map)
    check_console(a.elf, a.nm, a.console)
    for f in faults:
        print(f"check_image: {f}", file=sys.stderr)
    if faults:
        for suffix in (".elf", ".uf2", ".bin", ".hex", ".dis"):
            pathlib.Path(a.elf).with_suffix(suffix).unlink(missing_ok=True)
        print(f"check_image: {len(faults)} faults: the image is deleted", file=sys.stderr)
        return 1
    print(f"check_image: clean ({len(files)} files, comments {100 * total / size:.1f}% of the sources)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
