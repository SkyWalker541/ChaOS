#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# ChaOS: dist/brick/plastron/brick-leds.ko, the lights' kernel module, from
# dist/brick/plastron/source/brick-leds.c and src/lightfx.h, which the launcher
# draws its picture of them with. In plastron's kernel tree, built once as its
# own modules are (dist/brick/plastron/README.md).
#
#   tools/build-brick-leds.sh KERNEL_SRC KERNEL_OUT
set -e
K=${1:?usage: tools/build-brick-leds.sh KERNEL_SRC KERNEL_OUT}
O=${2:?usage: tools/build-brick-leds.sh KERNEL_SRC KERNEL_OUT}
ROOT=$(cd "$(dirname "$0")/.." && pwd)
W=/tmp/brick-leds-build          # one path, so the module is the same byte for byte
rm -rf "$W"; mkdir -p "$W"
cp "$ROOT/dist/brick/plastron/source/brick-leds.c" "$ROOT/src/lightfx.h" "$W/"
SUM=$(cat "$W/brick-leds.c" "$W/lightfx.h" | sha256sum | cut -c1-16)
printf 'obj-m := brick-leds.o\nccflags-y := -DCHAOS_SOURCES=\\"%s\\"\n' "$SUM" > "$W/Makefile"
make -s -C "$K" O="$O" ARCH=arm64 CROSS_COMPILE="${CROSS:-aarch64-linux-gnu-}" LOCALVERSION=+ M="$W" modules
aarch64-linux-gnu-strip --strip-debug "$W/brick-leds.ko"
install -m 644 "$W/brick-leds.ko" "$ROOT/dist/brick/plastron/brick-leds.ko"
rm -rf "$W"
