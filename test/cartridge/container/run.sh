#!/usr/bin/env bash
# SPDX-License-Identifier: BSD-3-Clause
# run.sh: run a command in the cartridge's reference build environment (container/Dockerfile).
#
#   test/cartridge/container/run.sh test/cartridge/container/build.sh   # build, compare with README.md
#   test/cartridge/container/run.sh                                     # a shell
#
# Needs Docker (or Podman with CONTAINER=podman).  The environment is built on first use and tagged with the
# Dockerfile's hash; PICOCIA_CART_IMAGE names a ready-made image instead (CI's).  The repository is mounted at
# its own path and the command runs in the current directory.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
engine="${CONTAINER:-docker}"
command -v "$engine" >/dev/null || { echo "run.sh: $engine not found" >&2; exit 2; }
tag="${PICOCIA_CART_IMAGE:-picocia-cart-build:$("$here/tag.sh")}"
if [ -n "${PICOCIA_CART_IMAGE:-}" ]; then
    "$engine" image inspect "$tag" >/dev/null 2>&1 || "$engine" pull -q "$tag" >&2
elif ! "$engine" image inspect "$tag" >/dev/null 2>&1; then
    echo "run.sh: building the build environment $tag (once per Dockerfile change)" >&2
    "$engine" build -q -t "$tag" "$here" >&2
fi
if common="$(git -C "$here" rev-parse --path-format=absolute --git-common-dir 2>/dev/null)"; then
    root="$(dirname "$common")"
else
    root="$(cd "$here/../../.." && pwd)"
fi
case "$PWD/" in "$root"/*) ;; *) echo "run.sh: run it from inside $root" >&2; exit 2 ;; esac
args=(--rm -v "$root:$root" -w "$PWD")
[ -t 0 ] && [ -t 1 ] && args+=(-it)
[ "$(uname -s)" = Linux ] && [ "$engine" = docker ] && args+=(--user "$(id -u):$(id -g)" -e HOME=/tmp)
[ $# -gt 0 ] || set -- bash
exec "$engine" run "${args[@]}" "$tag" "$@"
