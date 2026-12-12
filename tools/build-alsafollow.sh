#!/bin/sh
# ChaOS: dist/brick/libasound_module_pcm_chaosfollow.so, the ALSA plugin that
# moves a port's sound between the Bluetooth headset and the mixer while it
# runs (tools/alsafollow/chaos-follow.c says what and why). Built against the
# Brick's ALSA (its sysroot: the Buildroot one, or the fixture's,
# tools/fixtures/brick-sysroot, as brick-build.yml builds it to compare);
# installed beside the ALSA helper, in TortOS/ports/lib, and named in the
# configuration res/ports/sound.sh writes.
#
#   SYSROOT=<the Brick's sysroot> tools/build-alsafollow.sh [OUT]
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
S=${SYSROOT:-/tmp/claude-0/sysroot}
OUT=${1:-$ROOT/dist/brick/libasound_module_pcm_chaosfollow.so}
INC=$S/usr/include LIB=$S/usr/lib
[ -f "$INC/alsa/pcm_ioplug.h" ] || INC=$S/include LIB=$S/lib
[ -f "$INC/alsa/pcm_ioplug.h" ] || { echo "needs the Brick's sysroot (SYSROOT)" >&2; exit 1; }
# its own path left out, so the build is the same wherever it is made
aarch64-linux-gnu-gcc -std=gnu11 -O2 -Wall -Wextra -Werror -DPIC -shared -fPIC \
	-ffile-prefix-map="$ROOT"=. -isystem "$INC" -o "$OUT" "$ROOT/tools/alsafollow/chaos-follow.c" "$LIB/libasound.so.2"
aarch64-linux-gnu-strip --strip-unneeded "$OUT"
echo "built $OUT"
