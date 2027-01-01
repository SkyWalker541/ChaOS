#!/bin/sh
# ChaOS: dist/brick/btplayer, TortOS's with a headset that takes no volume told
# of (tools/btplayer.c, publish_mode). tools/chaos-image.sh puts it on the card
# in place of the one in TortOS's release image.
#
#   SYSROOT=<brick sysroot> DBUS=<root>/usr/lib tools/build-btplayer.sh [OUT]
#
# SYSROOT is tools/fixtures/brick-sysroot's; DBUS the folder with the system's
# own libdbus-1.so.3 (the root of TortOS's release image). The headers are this
# machine's libdbus-1-dev: one interface since 1.0.
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=${1:-$ROOT/dist/brick/btplayer}
: "${SYSROOT:?the Brick's sysroot}" "${DBUS:?the folder of the system libdbus-1.so.3}"
H=$(dirname "$(find /usr/lib -name dbus-arch-deps.h | head -1)")/..
aarch64-linux-gnu-gcc --sysroot="$SYSROOT" -O2 -mcpu=cortex-a53 -Wall -Wextra -std=gnu11 \
	-ffile-prefix-map="$ROOT"=. -I/usr/include/dbus-1.0 -I"$H" -o "$OUT" "$ROOT/tools/btplayer.c" \
	-L"$DBUS" -l:libdbus-1.so.3 -Wl,--allow-shlib-undefined
aarch64-linux-gnu-strip --strip-unneeded "$OUT"
echo "built $OUT"
