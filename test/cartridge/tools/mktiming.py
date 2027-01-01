#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
# Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord)
"""Write timing.inc: what the timing areas measure and expect, from the captures in tables/timing/.

Each change in a sweep's capture becomes two readings, the value before it and the one at it.  A count or a set of flags
moves by one known step at each change, and the last must come out as the capture has it, or nothing is written.
"""
import argparse
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
TABLES = os.path.join(os.path.dirname(HERE), "tables", "timing")

OTHER, CLOCK = 1, 2             # CF_OTHER: the other chip's timer and serial port are started; CF_CLOCK: shot_clock
ONE_SHOT = 12                   # the interrupt area's sweep, as a test's number
TESTS = 13
SOURCES, ROWS = ("TA", "TB", "BA", "SE"), "RDPLXYMNSCEK"

# A setting: the flags, the register read and its mask, the latches of the started Timer A and of the chip's own Timer A
# and Timer B, the chip's CRB and CRA, and the CRA that starts it.
SETTINGS = {
    "A": (0, 0x06, 0xFF, 5, 5, 0xFF, 0x31, 0x11, 0x51),
    "B": (0, 0x0D, 0xFF, 5, 5, 2, 0x31, 0x11, 0x51),
    "C": (0, 0x01, 0x80, 5, 5, 1, 0x33, 0x11, 0x51),
    "D": (0, 0x06, 0xFF, 5, 5, 0xFF, 0x71, 0x11, 0x51),
    "E": (OTHER, 0x04, 0xFF, 5, 0xFF, 0xFF, 0x00, 0x31, 0x51),
    "F": (OTHER, 0x06, 0xFF, 5, 0xFF, 0xFF, 0x31, 0x00, 0x51),
    "G": (OTHER, 0x0D, 0xFF, 5, 2, 0xFF, 0x00, 0x31, 0x51),
    "H": (OTHER, 0x0D, 0xFF, 5, 0xFF, 2, 0x31, 0x00, 0x51),
    "I": (OTHER, 0x01, 0x40, 5, 1, 0xFF, 0x00, 0x33, 0x51),
    "J": (OTHER, 0x06, 0xFF, 5, 6, 0xFF, 0x71, 0x11, 0x51),
    "OA": (0, 0x06, 0xFF, 0x28, 0x28, 0xFF, 0x51, 0x00, 0x19),
    "OB": (0, 0x06, 0xFF, 0x28, 0x28, 0xFF, 0x51, 0x00, 0x11),
    "OC": (0, 0x0D, 0xFF, 0x28, 0x28, 0, 0x51, 0x00, 0x19),
    **{str(n): (CLOCK, 0x06, 0xFF, 5, n, 0xFF, 0x31, 0x00, 0x51) for n in range(1, 6)},
}
DOWN = lambda v: (v - 1) & 0xFF
FLIP = lambda bit: lambda v: v ^ bit
# How each row's value moves at its changes, by the change's number.
STEPS = {"A": DOWN, "B": (0x02, 0x08), "C": FLIP(0x80), "D": DOWN, "E": DOWN, "F": DOWN, "G": (0x01, 0x08), "H": (0x02, 0x08),
         "I": FLIP(0x40), "OA": DOWN, "OB": DOWN, "OC": (0x01, 0x02)}
J_DELAY = 127


class TimingError(Exception):
    pass


def rows(name, folder=TABLES):
    """{label: the row's other words} of a capture's file, in order."""
    with open(os.path.join(folder, name), encoding="ascii") as f:
        lines = [line.split() for line in f if line.strip()]
    out = {w[0]: w[1:] for w in lines}
    if len(out) != len(lines):
        raise TimingError(f"{name}: a row is there twice")
    return out


def changes(label, words):
    """[(delay, value before it, value at it)] of a sweep's row, `first:delay delay ... =last`."""
    if ":" not in words[0] or not words[-1].startswith("="):
        raise TimingError(f"row {label}: not a sweep's")
    first, at = words[0].split(":")
    v, last = int(first, 16), int(words[-1][1:], 16)
    delays = [int(x, 16) for x in [at] + words[1:-1]]
    step, out = STEPS[label], []
    if sorted(set(delays)) != delays or delays[0] < 1 or not callable(step) and len(step) != len(delays):
        raise TimingError(f"row {label}: delays out of order, or not as many changes as its flags")
    for i, d in enumerate(delays):
        new = step(v) if callable(step) else v | step[i]
        out.append((d, v, new))
        v = new
    if v != last:
        raise TimingError(f"row {label}: its changes end at ${v:02X}, the capture at ${last:02X}")
    return out


def around(moves):
    """[(delay, value)]: the reading before each change and the one at it."""
    out = {}
    for d, before, after in moves:
        if out.setdefault(d - 1, before) != before:
            raise TimingError("two changes disagree about the delay between them")
        out[d] = after
    return sorted(out.items())


def sweeps(folder=TABLES):
    """{test: [(setting, phase, [(delay, value)])]}."""
    cnt, clock, control = rows("cnt.txt", folder), rows("clock.txt", folder), rows("control.txt", folder)
    one = lambda label, words: (label, 0, around(changes(label, words)))
    out = {0: [one(r, cnt[r]) for r in "ABC"], 1: [one(r, cnt[r]) for r in "EFGHI"], 2: [one("D", cnt["D"])],
           3: [], ONE_SHOT: [one("O" + r, control[r]) for r in "ABC"]}
    out[2] += [("J", p, [(J_DELAY, int(v, 16))]) for p, v in enumerate(cnt["J"])]
    for latch in range(1, 6):
        f, s, e, v = ([int(x, 16) for x in clock[f"{latch}{k}"]] for k in "FSEV")
        for p in range(8):
            if (latch, p) == (1, 0):
                continue                # it rests on the rows run before it
            period = s[p] - f[p]        # CNT rises at a steady rate, so the first and the last say how many there were
            if (e[p] - f[p]) % period:
                raise TimingError(f"latch {latch}, phase {p}: the last change is not a whole number of periods on")
            top = v[p] + (e[p] - f[p]) // period + 1
            if not 0xFE <= top <= 0xFF:
                raise TimingError(f"latch {latch}, phase {p}: a count from ${top:02X}, not from the start of a byte")
            out[3].append((str(latch), p, around([(f[p], top, top - 1), (s[p], top - 1, top - 2), (e[p], v[p] + 1, v[p])])))
    return out


def stops(folder=TABLES):
    """For Timer A put on CNT, the same by the byte's phase, and stopped: the first delay that shows the flag at each of 12
    phases, $FF for one not used.  Every byte must have made the eight counts the cartridge wants."""
    control = rows("control.txt", folder)
    out = []
    for flag, count in ("KL", "OP", "QR"):
        if set(control[count]) != {"08"}:
            raise TimingError(f"row {count}: a count that isn't 8")
        out.append([int(x, 16) for x in control[flag]])
    out[0][0] = 0xFF                    # it rests on the rows run before it
    return out


def twin(cell):
    """The second of two reads as an ASL's flags give it: C is its bit 7, and Z is set when the rest is 0."""
    return cell >> 7 | (0 if cell & 0x7F else 2)


def cells(kind, folder=TABLES):
    """One kind of chip's interrupt cells: U1's 48 rows of eight, then U2's."""
    table = rows(f"interrupts-{kind}.txt", folder)
    out = [[], []]
    for source in SOURCES:
        for row in ROWS:
            for chip, text in enumerate(table[source + row]):
                if len(text) != 16:
                    raise TimingError(f"row {source}{row} of {kind}: not eight cells")
                for i in range(0, 16, 2):
                    c = text[i:i + 2]
                    v = {"--": 0xFF, "**": 0xFE}.get(c)
                    if v is None:
                        v = twin(int(c, 16)) if row == "D" else int(c, 16)
                    out[chip].append(v)
    if [len(c) for c in out] != [384, 384]:
        raise TimingError(f"{kind}: {[len(c) for c in out]} cells")
    return out[0] + out[1]


def dot_bytes(data):
    data = list(data)
    return ["        .byte " + ", ".join(f"${b:02X}" for b in data[i:i + 16]) for i in range(0, len(data), 16)]


def render(folder=TABLES):
    names = list(SETTINGS)
    sw = sweeps(folder)
    out = ["; Generated from tables/timing/; not to be edited.", "",
           f"CF_OTHER = {OTHER}", f"CF_CLOCK = {CLOCK}", "", "        .macro SWEEP_TABLES"]
    for half, op in (("lo", "<"), ("hi", ">")):
        out.append(f"sw_{half}:  .byte " + ", ".join(f"{op}sw_{t}" if t in sw else "0" for t in range(TESTS)))
    out.append("sw_cfg:")
    for n in names:
        out += dot_bytes(SETTINGS[n])
    for t, recs in sw.items():
        if sum(len(r) for _c, _p, r in recs) > 256 - 1:
            raise TimingError(f"test {t} has more readings than the index holds")
        out.append(f"sw_{t}:")
        for c, p, r in recs:
            out += dot_bytes([names.index(c), p, len(r)] + [x for pair in r for x in pair])
        out += ["        .byte $FF"]
    out += ["        .endmacro", "        .macro STOP_TABLES", "st_first:"]
    for way in stops(folder):
        out += dot_bytes(way)
    two = rows("two-writes.txt", folder)
    out += ["        .endmacro", "        .macro TWO_TABLES", "tw_exp:"]
    for r in "ABCDE":
        out += dot_bytes(int(x, 16) for x in two[r])
    out += ["        .endmacro", "        .macro CELL_TABLES"]
    for half, op in (("lo", "<"), ("hi", ">")):
        out.append(f"ex_{half}:  .byte " + ", ".join(f"{op}(ex_cells + {384 * i})" for i in range(4)))
    out.append("ex_cells:")
    for kind in ("early", "late"):
        out += dot_bytes(cells(kind, folder))
    out += ["        .endmacro", ""]
    return "\n".join(out)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--tables", default=TABLES, help="the folder of captures")
    ap.add_argument("--out", required=True, help="the include to write")
    args = ap.parse_args(argv)
    try:
        text = render(args.tables)
        with open(args.out, "w", encoding="ascii") as f:
            f.write(text)
    except (OSError, KeyError, ValueError, TimingError) as e:
        print(f"mktiming.py: {e}", file=sys.stderr)
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main())
