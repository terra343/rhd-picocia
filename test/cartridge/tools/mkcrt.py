#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
# Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord)
"""Write the cartridge's CRT from its banks.

The CRT is an EasyFlash cartridge (hardware type 32) that starts in Ultimax mode: 64 banks of two 8K flash chips, ROML at
$8000 and ROMH at $A000, erased ($FF) where nothing is given.  Bank 0's EAPI slot must not start with `eapi`, or a Kung
Fu Flash puts its own driver there.

A CRT is a 64-byte header, then a 16-byte header and the data for each chip, all big endian.
"""
import argparse
import struct
import sys

HALF = 0x2000
BANKS = 64
EASYFLASH = 32
FLASH = 2
EAPI_AT = 0x1800        # in bank 0's ROMH: $F800 in Ultimax mode


def header():
    """The 64-byte CRT header; EXROM high and GAME low are Ultimax mode."""
    return (b"C64 CARTRIDGE   " + struct.pack(">IHH", 0x40, 0x0100, EASYFLASH) + bytes([1, 0]) + bytes(6)
            + b"CIAGNOSTICS".ljust(32, b"\0"))


def chip(bank, load, data):
    """One chip packet: its 16-byte header and the data."""
    return b"CHIP" + struct.pack(">IHHHH", 0x10 + len(data), FLASH, bank, load, len(data)) + data


def easyflash(roml, romh, banks=None):
    """The CRT: the two halves in bank 0, and in the others `banks`, {bank: up to 16K, ROML then ROMH}."""
    if len(roml) != HALF or len(romh) != HALF:
        raise ValueError(f"each half must be {HALF} bytes, got {len(roml)} and {len(romh)}")
    if romh[EAPI_AT:EAPI_AT + 4].lower() == b"eapi":
        raise ValueError("bank 0's ROMH holds an EAPI signature at $1800, and the cartridge carries no driver")
    image = {0: roml + romh}
    for bank, data in (banks or {}).items():
        if not 1 <= bank < BANKS or len(data) > 2 * HALF:
            raise ValueError(f"bank {bank} with {len(data)} bytes: a bank is 1 to {BANKS - 1} and at most {2 * HALF}")
        image[bank] = data
    out = header()
    for bank in range(BANKS):
        data = image.get(bank, b"").ljust(2 * HALF, b"\xFF")
        out += chip(bank, 0x8000, data[:HALF]) + chip(bank, 0xA000, data[HALF:])
    return out


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--roml", required=True, help="bank 0's ROML, 8K")
    ap.add_argument("--romh", required=True, help="bank 0's ROMH, 8K")
    ap.add_argument("--bank", action="append", default=[], metavar="N=FILE",
                    help="bank N's bytes, up to 16K, ROML then ROMH; may be given for several banks")
    ap.add_argument("--crt", required=True, help="the file to write")
    args = ap.parse_args(argv)
    try:
        with open(args.roml, "rb") as f:
            roml = f.read()
        with open(args.romh, "rb") as f:
            romh = f.read()
        banks = {}
        for spec in args.bank:
            n, sep, path = spec.partition("=")
            if not sep or not n.isdigit() or int(n) in banks:
                raise ValueError(f"--bank {spec}: wanted N=FILE, each bank once")
            with open(path, "rb") as f:
                banks[int(n)] = f.read()
        data = easyflash(roml, romh, banks)     # before the file is opened, so a refused input leaves none
        with open(args.crt, "wb") as f:
            f.write(data)
    except (OSError, ValueError) as e:
        print(f"mkcrt.py: {e}", file=sys.stderr)
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main())
