#!/bin/sh
# ChaOS: dist/brick/libasound_module_pcm_chaosfollow.so, the ALSA plugin that
# moves a port's sound between the Bluetooth headset and the mixer while it
# runs (tools/alsafollow/chaos-follow.c says what and why). Built against the
# Brick's ALSA (its sysroot); installed beside the ALSA helper, in
# TortOS/ports/lib, and named in the configuration res/ports/sound.sh writes.
#
#   SYSROOT=<the Brick's sysroot> tools/build-alsafollow.sh
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
S=${SYSROOT:-/tmp/claude-0/sysroot}
[ -f "$S/usr/include/alsa/pcm_ioplug.h" ] || { echo "needs the Brick's sysroot (SYSROOT)" >&2; exit 1; }
aarch64-linux-gnu-gcc --sysroot="$S" -std=gnu11 -O2 -Wall -Wextra -Werror -DPIC -shared -fPIC \
	-o "$ROOT/dist/brick/libasound_module_pcm_chaosfollow.so" "$ROOT/tools/alsafollow/chaos-follow.c" -lasound
aarch64-linux-gnu-strip --strip-unneeded "$ROOT/dist/brick/libasound_module_pcm_chaosfollow.so"
echo "built dist/brick/libasound_module_pcm_chaosfollow.so"
