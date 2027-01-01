#!/bin/sh
# ChaOS: one screenshot from the native build (make native) on a stage
# (tools/mkstage.sh).
#
#   tools/shot.sh STAGE_DIR OUT.png [--shot flags...]
#
# The flags are the build's own (src/main.c, after "--shot": --syspage N,
# --netpage N, --remap TAG [row], --bluetooth, --menu N and the rest).
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
S=${1:?usage: tools/shot.sh STAGE_DIR OUT.png [flags]}
OUT=${2:?usage: tools/shot.sh STAGE_DIR OUT.png [flags]}
shift 2
case "$OUT" in /*) ;; *) OUT=$PWD/$OUT ;; esac
mkdir -p "$(dirname "$OUT")"
cd "$ROOT"
TORTOS_ROOT=$S/root TORTOS_ROMS=$S/roms TORTOS_CARD=$S/card TORTOS_USERDATA=$S/ud \
TORTOS_LIGHTS=${TORTOS_LIGHTS:-brick} TORTOS_SHARED=$S/root TORTOS_FONT=res/fonts/menu.ttf TORTOS_NAMES=res/fonts/names SDL_VIDEODRIVER=offscreen \
	timeout 60 ./build-native/tortos --shot "$OUT" "$@"
test -s "$OUT"
