#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# ChaOS: tools/supergrafx-check.c on the SuperGrafx core as committed (or the
# one given), under qemu-user.
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd)
CORE=${1:-$ROOT/dist/brick/mednafen_supergrafx_libretro.so}
fail() { echo "  FAIL $*" >&2; exit 1; }
for t in aarch64-linux-gnu-gcc qemu-aarch64; do
	command -v $t > /dev/null || fail "needs $t (apt install gcc-aarch64-linux-gnu qemu-user): no check is skipped"
done
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
aarch64-linux-gnu-gcc -std=gnu11 -O1 -Wall -Wextra -o "$W/check" "$ROOT/tools/supergrafx-check.c" -ldl
qemu-aarch64 -L "$(dirname "$(aarch64-linux-gnu-gcc -print-file-name=libc.so.6)")/.." "$W/check" "$CORE" "$W"
