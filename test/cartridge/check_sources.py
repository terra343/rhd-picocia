#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
# Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord)
"""Stop the cartridge's build if its sources hold unused code or story-telling comments.

usage: check_sources.py FILE_OR_DIR...      (.s, .inc and .cfg files)

It is to the cartridge what firmware/check_image.py is to the firmware, and takes its list of names and its longest
comment from there.  It finds:
  - labels, equates, macros, variables, imports, exports and includes that nothing uses;
  - variables that are written and never read, and instructions that nothing can reach;
  - build switches;
  - comments that name a reference, a test, a tool, an image, an issue or a date, that are too long, or that take up
    too much of a file.
It reads the files as one program, so give it all of them.  It cannot tell that code with a label never runs, and takes
one jmp after another for a jump table.
Exit 0: clean.  1: one or more faults, each printed.  2: nothing to check.
"""
import argparse
import importlib.util
import pathlib
import re
import sys

FIRMWARE = pathlib.Path(__file__).resolve().parents[2] / "firmware" / "check_image.py"
_spec = importlib.util.spec_from_file_location("check_image", FIRMWARE)
check_image = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(check_image)

# What the cartridge's comments may not name besides check_image's list.
NAMES = re.compile(
    r"\bPCR\d+|\bPCREC|\brecord prg\b|\bhost (?:test|model|check|tool)s?\b|\bbench\b|\bsp sweep\b|\bloopback_plug\b|"
    r"\bsurvey|\bowner\b|\bdocs/|\btest_\w+|\w+\.sh\b|\b\d{1,2} (?:january|february|march|april|may|june|july|august|september|"
    r"october|november|december)\b", re.I)
IMMEDIATE = re.compile(r"\b(?:lda|ldx|ldy|cmp|cpx|cpy|and|ora|eor|adc|sbc) #\d+", re.I)    # an operand, not an issue
COMMENT_LINES = check_image.COMMENT_LINES
COMMENT_SHARE = 0.25    # of the characters in each file, licence lines aside

# Symbols that no source line reads, each with what does.
READ_ELSEWHERE = {
    r"READINGS_LAYOUT|AREA_(?:AT|RD)_\d+": "tools/mktable.py cuts the expected table by them",
}

WORD = re.compile(r"@?[A-Za-z_]\w*")
LABEL = re.compile(r"\s*(@?[A-Za-z_]\w*):(?!=)")
EQUATE = re.compile(r"\s*([A-Za-z_]\w*)\s*:?=")
MACRO = re.compile(r"\s*\.(?:mac|macro|define)\s+([A-Za-z_]\w*)\s*(.*)", re.I)
DECLARE = re.compile(r"\s*\.(import|importzp|export|exportzp|global|globalzp)\b(.*)", re.I)
INCLUDE = re.compile(r'\s*\.include\s+"([^"]+)"', re.I)
CONDITION = re.compile(r"\s*\.(if\w*|elseif)\b(.*)", re.I)
INSTRUCTION = re.compile(
    r"(?:adc|and|asl|bcc|bcs|beq|bit|bmi|bne|bpl|brk|bvc|bvs|clc|cld|cli|clv|cmp|cpx|cpy|dec|dex|dey|eor|inc|inx|iny|jmp|"
    r"jsr|lda|ldx|ldy|lsr|nop|ora|pha|php|pla|plp|rol|ror|rti|rts|sbc|sec|sed|sei|sta|stx|sty|tax|tay|tsx|txa|txs|tya)\b",
    re.I)
DATA = re.compile(r"\s*\.(?:res|byte|word)\b", re.I)
AWAY = re.compile(r"(?:jmp|rts|rti)\b", re.I)
STORE = re.compile(r"\s*(?:sta|stx|sty)\s+([A-Za-z_]\w*)\b[^()]*$", re.I)


def split(line, mark):
    """A line's code, with its strings blanked, and its comment or None."""
    out, i = [], 0
    while i < len(line):
        ch = line[i]
        if ch == mark:
            return "".join(out), line[i:]
        end = line.find(ch, i + 1) if ch == '"' or (ch == "'" and line[i + 2:i + 3] == "'") else -1
        if end > 0:
            out.append(ch + " " * (end - i - 1) + ch)
            i = end + 1
        else:
            out.append(ch)
            i += 1
    return "".join(out), None


class Source:
    def __init__(self, path):
        self.path = path
        self.text = path.read_text(encoding="utf-8")
        self.lines = self.text.split("\n")
        parts = [split(ln, "#" if path.suffix == ".cfg" else ";") for ln in self.lines]
        self.code = [c for c, _ in parts]
        self.comments = [c for _, c in parts]
        self.defined, self.uses, self.declared = {}, {}, {}
        self.includes, self.params, self.stores, self.macro_uses = [], set(), {}, set()
        if path.suffix != ".cfg":
            self.parse()

    def parse(self):
        in_macro = False
        for n, code in enumerate(self.code, 1):
            if re.match(r"\s*\.(?:end)?mac", code, re.I):
                in_macro = ".end" not in code.lower()
            if in_macro:
                self.macro_uses.update(w for w in WORD.findall(LABEL.sub("", code, count=1)) if w.startswith("@"))
            inc = INCLUDE.match(self.lines[n - 1])
            if inc:
                self.includes.append((n, inc.group(1)))
                continue
            dec = DECLARE.match(code)
            if dec:
                for w in WORD.findall(dec.group(2)):
                    self.declared.setdefault(w, []).append((n, dec.group(1).lower().removesuffix("zp")))
                continue
            rest = code
            mac, lab, equ = MACRO.match(code), LABEL.match(code), EQUATE.match(code)
            if mac:
                self.defined.setdefault(mac.group(1), (n, "macro"))
                self.params.update(WORD.findall(mac.group(2)) if ".define" not in code.lower() else [])
                rest = mac.group(2)
            elif lab:
                rest = code[lab.end():]
                if not lab.group(1).startswith("@"):
                    self.defined.setdefault(lab.group(1), (n, "variable" if DATA.match(rest) else "label"))
            elif equ:
                self.defined.setdefault(equ.group(1), (n, "equate"))
                rest = code[equ.end():]
            rep = re.match(r"\s*\.repeat\b.*,\s*(\w+)\s*$", code, re.I)
            if rep:
                self.params.add(rep.group(1))
            store = STORE.match(rest)
            for w in WORD.findall(rest):
                self.uses.setdefault(w, []).append(n)
            if store:
                self.stores[store.group(1)] = self.stores.get(store.group(1), 0) + 1


def read(paths):
    files = []
    for p in map(pathlib.Path, paths):
        files += sorted(q for q in p.iterdir() if q.suffix in (".s", ".inc", ".cfg")) if p.is_dir() else [p]
    return [Source(p) for p in files]


def check_comments(sources, fault):
    worst = 0
    for s in sources:
        total = 0
        blocks = []         # [first line, last line or None if code shares it, the comment's lines]
        for n, (code, c) in enumerate(zip(s.code, s.comments), 1):
            if c is None or "SPDX-License-Identifier" in c or "Copyright" in c:
                continue
            total += len(c)
            alone = not code.strip()
            if alone and blocks and blocks[-1][1] == n - 1:
                blocks[-1][1] = n
                blocks[-1][2].append(c)
            else:
                blocks.append([n, n if alone else None, [c]])
        for first, _, lines in blocks:
            while lines and not lines[0].strip("; #\t"):
                lines.pop(0)
                first += 1
            while lines and not lines[-1].strip("; #\t"):
                lines.pop()
            for k, c in enumerate(lines):
                m = check_image.NAMES.search(IMMEDIATE.sub("", c)) or NAMES.search(c)
                if m:
                    fault(s, first + k, f"a comment names '{m.group()}'")
            if len(lines) > COMMENT_LINES:
                fault(s, first, f"a comment of {len(lines)} lines (at most {COMMENT_LINES})")
        share = total / max(len(s.text), 1)
        worst = max(worst, share)
        if share > COMMENT_SHARE:
            fault(s, 0, f"comments are {100 * share:.1f}% of the file (at most {100 * COMMENT_SHARE:.0f}%)")
    return worst


def check_symbols(sources, fault):
    by_name = {s.path.name: s for s in sources}
    includes = {s: [by_name[i] for _, i in s.includes if i in by_name] for s in sources}
    declared_for_all = {n for s in sources if s.path.suffix == ".inc" for n in s.declared}
    visible = declared_for_all | {n for s in sources if s.path.suffix == ".inc" for n in s.defined} | {
        n for s in sources for n, how in s.declared.items() if any(kind != "import" for _, kind in how)}

    def used_in(s, name):       # an include's macros use names of the file that includes it
        return name in s.uses or any(name in i.uses for i in includes[s])

    def users(s, name):
        """The files that use the symbol `name` of file s."""
        near = [s, *includes[s]]
        far = [t for t in sources if t not in near and name not in t.defined] if name in visible else []
        return [t for t in near + far if name in t.uses]

    for s in sources:
        for name, (n, kind) in s.defined.items():
            if any(re.fullmatch(p, name) for p in READ_ELSEWHERE):
                continue
            used = users(s, name)
            stores = sum(t.stores.get(name, 0) for t in used)
            if not used:
                fault(s, n, f"nothing uses the {kind} {name}")
            elif kind == "variable" and stores and stores == sum(len(t.uses[name]) for t in used):
                fault(s, n, f"the variable {name} is written and never read")
        for name, how in s.declared.items():
            for n, kind in how:
                if kind == "import" and not used_in(s, name):
                    fault(s, n, f"imports {name}, which it doesn't use")
                if kind == "export" and name in s.defined and name not in declared_for_all and not any(
                        used_in(t, name) and name not in t.defined for t in sources if t is not s):
                    fault(s, n, f"exports {name}, which no other file uses")
                if kind == "global" and not any(name in t.defined for t in sources):
                    fault(s, n, f"declares {name}, which no file defines")
        for n, inc in s.includes:
            t = by_name.get(inc)
            if t and not any(w in s.uses or w in s.defined for w in [*t.defined, *t.declared]):
                fault(s, n, f"includes {inc} and uses nothing in it")


def check_local_labels(sources, fault):
    """Labels such as @loop, which belong to the ordinary label above them; a macro may use one its caller has."""
    macros = {w for s in sources for w in s.macro_uses}
    for s in sources:
        if s.path.suffix == ".cfg":
            continue
        labels, words = {}, set()
        for n, code in enumerate([*s.code, "end:"], 1):
            lab = LABEL.match(code)
            if lab and not lab.group(1).startswith("@"):
                for name in labels.keys() - words - macros:
                    fault(s, labels[name], f"nothing uses the label {name}")
                labels, words = {}, set()
            elif lab:
                labels[lab.group(1)] = n
            words.update(WORD.findall(code[lab.end():] if lab else code))


def check_flow(sources, fault):
    for s in sources:
        away = None
        for n, code in enumerate(s.code if s.path.suffix != ".cfg" else [], 1):
            t = code.strip()
            if not t or t.lower().startswith((".assert", ".export", ".import")):
                continue
            if INSTRUCTION.match(t):
                if away and not (away.lower().startswith("jmp") and t.lower().startswith("jmp")):     # a jump table
                    fault(s, n, f"nothing can reach '{t}' after '{away}'")
                away = t if AWAY.match(t) else None
                continue
            last = re.sub(r"^(?:@?\w*):\s*", "", t)
            away = last if last != t and AWAY.match(last) else None


def check_switches(sources, fault):
    for s in sources:
        for n, code in enumerate(s.code if s.path.suffix != ".cfg" else [], 1):
            m = CONDITION.match(code)
            if m and not s.params & set(WORD.findall(m.group(2))):
                fault(s, n, f"a build switch, .{m.group(1)}{m.group(2).rstrip()}")


def main(argv=None):
    ap = argparse.ArgumentParser(description="fail on unused code or story-telling comments in the cartridge's sources")
    ap.add_argument("paths", nargs="+", metavar="FILE_OR_DIR")
    try:
        sources = read(ap.parse_args(argv).paths)
    except OSError as e:
        print(f"check_sources: {e}", file=sys.stderr)
        return 2
    if not any(s.text for s in sources):
        print("check_sources: no .s, .inc or .cfg file to check", file=sys.stderr)
        return 2
    faults = []

    def fault(source, line, what):
        faults.append((str(source.path), line, f"{source.path.name}:{line}" if line else source.path.name, what))

    share = check_comments(sources, fault)
    for check in (check_symbols, check_local_labels, check_flow, check_switches):
        check(sources, fault)
    for _, _, where, what in sorted(faults):
        print(f"check_sources: {where}: {what}", file=sys.stderr)
    if faults:
        print(f"check_sources: {len(faults)} faults", file=sys.stderr)
        return 1
    print(f"check_sources: clean ({len(sources)} files, comments at most {100 * share:.1f}% of a file)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
