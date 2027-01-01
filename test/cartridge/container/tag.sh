#!/usr/bin/env bash
# SPDX-License-Identifier: BSD-3-Clause
# tag.sh: the reference build environment's tag: the first 12 hex digits of its Dockerfile's SHA-256.
set -euo pipefail
f="$(cd "$(dirname "$0")" && pwd)/Dockerfile"
{ sha256sum "$f" 2>/dev/null || shasum -a 256 "$f"; } | cut -c1-12
