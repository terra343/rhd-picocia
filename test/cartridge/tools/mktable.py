#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
# Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord)
"""Write the expected table's EasyFlash bank: expected.inc cut into a slice for each area and chip.

From $8000 it holds a directory: for each area and chip, at 4 * (2 * area + chip), the slice's address and its length, both
little endian.  A slice is the area's reading count in two bytes, a value for each reading, 0 for one that isn't graded,
and a graded bit for each, the first reading's in bit 0.  An area with no readings has a slice of count 0.
"""
import argparse
import re
import sys

AREAS = 16
BANK = 0x4000           # ROML and ROMH
BASE = 0x8000           # in a 16K window
DIRECTORY = 4 * 2 * AREAS
RAM_SLICE = 0x0380      # its room in RAM


class TableError(Exception):
    pass


def _bytes_after(lines, name):
    out = []
    for line in lines[lines.index(name + ":") + 1:]:
        if not line.startswith("        .byte "):
            break
        out += [int(x.strip().lstrip("$"), 16) for x in line.split(".byte")[1].split(",")]
    return out


def read_inc(text):
    """(layout, count, readings) from an expected.inc: 2 * count (graded, value) pairs, U1's first."""
    def const(name):
        m = re.search(rf"^{name}\s*=\s*(\d+)", text, re.M)
        if not m:
            raise TableError(f"the table has no {name}")
        return int(m.group(1))
    layout, count = const("EXP_LAYOUT"), const("EXP_COUNT")
    lines = text.split("\n")
    try:
        packed = _bytes_after(lines, "exp_graded")
        vals = [_bytes_after(lines, "exp_vals"), _bytes_after(lines, "exp_vals2")]
    except ValueError as e:
        raise TableError(f"the table is missing a label: {e}") from e
    if len(packed) != (2 * count + 7) // 8:
        raise TableError(f"{len(packed)} bytes of graded bits for {2 * count} readings")
    bits = [(b >> k) & 1 for b in packed for k in range(8)][:2 * count]
    out = []
    for chip in (0, 1):
        mine = bits[chip * count:(chip + 1) * count]
        if len(vals[chip]) != sum(mine):
            raise TableError(f"U{chip + 1} has {len(vals[chip])} values for {sum(mine)} graded readings")
        it = iter(vals[chip])
        out += [(b, next(it) if b else 0) for b in mine]
    return layout, count, out


def read_areas(path):
    """{area: (first reading, count)} from the layout include, and its layout and count."""
    with open(path, encoding="utf-8") as f:
        text = f.read()
    def const(name):
        m = re.search(rf"^{name}\s*=\s*(\d+)", text, re.M)
        return int(m.group(1)) if m else None
    areas = {}
    for n in range(AREAS):
        at, rd = const(f"AREA_AT_{n}"), const(f"AREA_RD_{n}")
        if (at is None) != (rd is None):
            raise TableError(f"area {n} has only one of AREA_AT_{n} and AREA_RD_{n}")
        if at is not None:
            areas[n] = (at, rd)
    layout, count = const("READINGS_LAYOUT"), const("READINGS_COUNT")
    if layout is None or count is None:
        raise TableError(f"{path}: no READINGS_LAYOUT or READINGS_COUNT")
    return areas, layout, count


def bank(readings, count, areas):
    """The bank's 16K for a table of 2 * count readings cut by `areas`."""
    spans = sorted(areas.values())
    at = 0
    for first, n in spans:
        if first != at or n <= 0:
            raise TableError(f"the areas don't tile the readings: one starts at {first}, where {at} was due")
        at += n
    if at != count:
        raise TableError(f"the areas end at reading {at}, not at the table's {count}")
    directory, body = bytearray(), bytearray()
    for area in range(AREAS):
        for chip in (0, 1):
            first, n = areas.get(area, (0, 0))
            mine = readings[chip * count + first:chip * count + first + n]
            bits = [sum(g << k for k, (g, _v) in enumerate(mine[i:i + 8])) for i in range(0, n, 8)]
            piece = bytes([n & 0xFF, n >> 8]) + bytes(v for _g, v in mine) + bytes(bits)
            if len(piece) > RAM_SLICE:
                raise TableError(f"area {area}'s slice is {len(piece)} bytes, more than the {RAM_SLICE} RAM holds")
            addr = BASE + DIRECTORY + len(body)
            directory += bytes([addr & 0xFF, addr >> 8, len(piece) & 0xFF, len(piece) >> 8])
            body += piece
    out = bytes(directory + body)
    if len(out) > BANK:
        raise TableError(f"the table takes {len(out)} bytes, more than a bank's {BANK}")
    return out + b"\xFF" * (BANK - len(out))


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--table", required=True, help="the expected table, expected.inc")
    ap.add_argument("--layout-inc", required=True, help="the layout include, src/layout.inc")
    ap.add_argument("--out", required=True, help="the bank's 16K, ROML then ROMH")
    args = ap.parse_args(argv)
    try:
        with open(args.table, encoding="utf-8") as f:
            layout, count, readings = read_inc(f.read())
        areas, want_layout, want_count = read_areas(args.layout_inc)
        if (layout, count) != (want_layout, want_count):
            raise TableError(f"the table is layout {layout} with {count} readings, the cartridge layout {want_layout} "
                             f"with {want_count}")
        data = bank(readings, count, areas)
        with open(args.out, "wb") as f:
            f.write(data)
    except (OSError, TableError) as e:
        print(f"mktable.py: {e}", file=sys.stderr)
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main())
