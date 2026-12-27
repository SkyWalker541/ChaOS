#!/bin/sh
# ChaOS: dist/brick/usbrole, plastron's with a headset's microphone kept out of
# its own earphones (tools/usbrole/monitor.h says what broke). Static, so it
# needs nothing of the root it goes into; tools/chaos-image.sh puts it there.
#
#   tools/build-usbrole.sh [OUT]
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=${1:-$ROOT/dist/brick/usbrole}
aarch64-linux-gnu-gcc -std=gnu11 -Os -mcpu=cortex-a53 -Wall -Wextra -Werror -static \
	-ffile-prefix-map="$ROOT"=. -o "$OUT" "$ROOT/tools/usbrole/usbrole.c"
aarch64-linux-gnu-strip --strip-unneeded "$OUT"
echo "built $OUT"
