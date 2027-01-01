#!/bin/sh
# SPDX-License-Identifier: BSD-3-Clause
# Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord)
#
# Builds CIAgnostics, cart.crt, with ca65 and ld65, and prints its SHA-256: build.sh [OUTDIR].
# A build that fails leaves no cart.crt behind.  A release is built only in the reference container.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
out=${1:-$here/build}
mkdir -p "$out"
out=$(cd "$out" && pwd)
src="$here/src"

trap '[ $? = 0 ] || rm -f "$out/cart.crt"' EXIT

python3 -I "$here/check_sources.py" "$src" "$here/rom.cfg"
python3 -I "$here/tools/mktiming.py" --out "$out/timing.inc"
for m in vars rg timers icr polls tod todrep sp po xt rom win ui pico tm tmrun; do  # -g puts every label in rom.lbl
    ca65 -g -t none -I "$src" -I "$out" --bin-include-dir "$src" -l "$out/$m.lst" -o "$out/$m.o" "$src/$m.s"
done
(cd "$out" && ld65 -C "$here/rom.cfg" -m rom.map -Ln rom.lbl -o rom.out rom.o rg.o timers.o icr.o polls.o tod.o \
    todrep.o sp.o po.o xt.o vars.o win.o ui.o pico.o tm.o tmrun.o)
python3 -I "$here/tools/mktable.py" --table "$here/tables/expected.inc" --layout-inc "$src/layout.inc" \
    --out "$out/cart_bank1.bin"
python3 -I "$here/tools/mkcrt.py" --roml "$out/cart_roml.bin" --romh "$out/cart_romh.bin" \
    --bank 1="$out/cart_bank1.bin" --bank 2="$out/cart_bank2.bin" --bank 3="$out/cart_bank3.bin" \
    --bank 4="$out/cart_bank4.bin" --crt "$out/cart.crt"
{ sha256sum "$out/cart.crt" 2>/dev/null || shasum -a 256 "$out/cart.crt"; } | sed 's# .*#  cart.crt#'
