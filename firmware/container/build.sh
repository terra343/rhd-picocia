#!/usr/bin/env bash
# build.sh: build the image as released and compare its SHA-256 with the one README.md records.
# In the reference environment: firmware/container/run.sh firmware/container/build.sh [BUILD_DIR]
# Exit: 0 the bytes match README.md; 1 the build failed; 3 other bytes (a working image, not the released one).
set -euo pipefail
fw="$(cd "$(dirname "$0")/.." && pwd)"
out="${1:-$fw/build}"
epoch=$(sed -n 's/^export SOURCE_DATE_EPOCH=\([0-9]*\).*/\1/p' "$fw/README.md" | head -1)
want=$(grep -oE '^    [0-9a-f]{64}$' "$fw/README.md" | head -1 | tr -d ' ')
[ -n "$epoch" ] && [ -n "$want" ] || { echo "build.sh: README.md gives no SOURCE_DATE_EPOCH or SHA-256" >&2; exit 1; }
unset CFLAGS CXXFLAGS ASMFLAGS LDFLAGS
export SOURCE_DATE_EPOCH="$epoch"
{ cmake -S "$fw" -B "$out" -G Ninja && cmake --build "$out" --target picocia_ls; } >/dev/null || exit 1
got=$({ sha256sum "$out/picocia_ls.uf2" 2>/dev/null || shasum -a 256 "$out/picocia_ls.uf2"; } | cut -d' ' -f1)
echo "$out/picocia_ls.uf2"
if [ "$got" = "$want" ]; then echo "MATCH $got"; else echo "DIFF  $got"; echo "want  $want"; exit 3; fi
