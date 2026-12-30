#!/usr/bin/env bash
# run.sh: run a command in the reference build environment (container/Dockerfile; README.md).
#
#   firmware/container/run.sh firmware/container/build.sh    # build the image, compare its SHA-256 with README.md
#   firmware/container/run.sh cmake -S firmware -B build -G Ninja
#   firmware/container/run.sh                                # a shell
#
# Needs Docker or Podman (CONTAINER=podman picks Podman).  The environment is built on first use, which takes several
# minutes, and tagged with the Dockerfile's hash; PICOCIA_BUILD_IMAGE names a ready-made image instead.  The
# repository is mounted at its own path and the command runs in the current directory.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
engine="${CONTAINER:-docker}"
command -v "$engine" >/dev/null || { echo "run.sh: $engine not found (README.md)" >&2; exit 2; }
tag="${PICOCIA_BUILD_IMAGE:-picocia-build:$("$here/tag.sh")}"
if [ -n "${PICOCIA_BUILD_IMAGE:-}" ]; then
    "$engine" image inspect "$tag" >/dev/null 2>&1 || "$engine" pull -q "$tag" >&2
elif ! "$engine" image inspect "$tag" >/dev/null 2>&1; then
    echo "run.sh: building the build environment $tag (once per Dockerfile change; several minutes)" >&2
    "$engine" build -q -t "$tag" "$here" >&2
fi
if common="$(git -C "$here" rev-parse --path-format=absolute --git-common-dir 2>/dev/null)"; then
    root="$(dirname "$common")"
else
    root="$(cd "$here/../.." && pwd)"   # not a git checkout: the directory that holds firmware/
fi
case "$PWD/" in "$root"/*) ;; *) echo "run.sh: run it from inside $root" >&2; exit 2 ;; esac
args=(--rm -v "$root:$root" -w "$PWD")
[ -t 0 ] && [ -t 1 ] && args+=(-it)
[ "$(uname -s)" = Linux ] && [ "$engine" = docker ] && args+=(--user "$(id -u):$(id -g)" -e HOME=/tmp)
# the build variables a caller sets on the host reach the command inside: SOURCE_DATE_EPOCH (the .uf2 carries the
# build date it sets) and KEEP, for a caller's own script
for v in KEEP SOURCE_DATE_EPOCH; do
    [ -n "${!v:-}" ] && args+=(-e "$v=${!v}")
done
[ $# -gt 0 ] || set -- bash
exec "$engine" run "${args[@]}" "$tag" "$@"
