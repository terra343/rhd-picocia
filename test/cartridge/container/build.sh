#!/usr/bin/env bash
# SPDX-License-Identifier: BSD-3-Clause
# build.sh: build the cartridge as released and compare its SHA-256 with the one README.md records.
# In the reference environment: test/cartridge/container/run.sh test/cartridge/container/build.sh [OUTDIR]
# Exit: 0 the hash matches README.md; 1 the build failed; 3 other bytes (a working cartridge, not the released one).
set -euo pipefail
cart="$(cd "$(dirname "$0")/.." && pwd)"
out="${1:-$cart/build}"
got=$(sh "$cart/build.sh" "$out" | grep -oE "^[0-9a-f]{64}") || exit 1
want=$(grep -oE "^    [0-9a-f]{64}$" "$cart/README.md" | tr -d ' ') || true
[ -n "$want" ] || { echo "build.sh: README.md records no SHA-256" >&2; exit 1; }
[ "$got" = "$want" ] || { echo "DIFF  $got  cart.crt"; echo "want  $want"; exit 3; }
echo "MATCH $got  cart.crt"
