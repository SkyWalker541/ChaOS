#!/bin/sh
# ChaOS Slider Test, a port for trying the slider switch (tools/slidertest/chaos-slidertest.c):
# a zip to unpack into the card's Roms/Ports, as a port's zip is. Not part of
# ChaOS's image; for testing a device, the Brick Pro first.
#
#   tools/build-slidertest.sh SYSROOT OUT.zip
set -e
SYSROOT=$(cd "${1:?usage: $0 SYSROOT OUT.zip}" && pwd)
OUT=${2:?usage: $0 SYSROOT OUT.zip}
case "$OUT" in /*) ;; *) OUT=$(pwd)/$OUT ;; esac
ROOT=$(cd "$(dirname "$0")/.." && pwd)
W=$(mktemp -d)
trap 'rm -rf "$W"' EXIT
mkdir -p "$W/chaosslidertest"
aarch64-linux-gnu-gcc --sysroot="$SYSROOT" -O2 -Wall -Wextra -I"$SYSROOT/usr/include/SDL2" -D_REENTRANT \
	-o "$W/chaosslidertest/chaos-slidertest" "$ROOT/tools/slidertest/chaos-slidertest.c" \
	-L"$SYSROOT/usr/lib" -Wl,-rpath-link,"$SYSROOT/usr/lib" -lSDL2 -lSDL2_ttf -lm
aarch64-linux-gnu-strip "$W/chaosslidertest/chaos-slidertest"
cp "$ROOT/tools/slidertest/slidertest.gptk" "$W/chaosslidertest/"
cp "$ROOT/res/fonts/menu.ttf" "$W/chaosslidertest/font.ttf"
cp "$ROOT/res/fonts/OFL.txt" "$W/chaosslidertest/font-OFL.txt"
cp "$ROOT/tools/slidertest/ChaOS Slider Test.sh" "$W/"
chmod +x "$W/ChaOS Slider Test.sh" "$W/chaosslidertest/chaos-slidertest"
rm -f "$OUT"
(cd "$W" && zip -qr "$OUT" "ChaOS Slider Test.sh" chaosslidertest)
echo "wrote $OUT"
