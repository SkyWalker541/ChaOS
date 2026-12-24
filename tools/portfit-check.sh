#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# ChaOS: make check-portfit. Ports' SDL, built here from what ships
# (dist/brick/portlibs-source.tar.xz and its patches), on a stand-in for the
# Brick's screen (tools/portfit-shim.c), drawing off-screen with Mesa.
#
# What broke: a game that set its window's size after making it had its
# picture in the bottom left corner (TMNT: Shredder's Revenge, 2.9.3-test's
# first image and every release before, 2026-12-24). And its pictures were
# slanted: the driver lays out wrong a compressed texture made empty and then
# filled (measured on a Brick Pro).
#
#   tools/portfit-check.sh BUILD_DIR
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
B=$1
[ -n "$B" ] || { echo "usage: tools/portfit-check.sh BUILD_DIR" >&2; exit 2; }
skip() { echo "portfit: skipped ($*)"; exit 0; }
[ -f /usr/include/GLES3/gl3.h ] && [ -f /usr/include/EGL/egl.h ] || skip "no OpenGL ES headers here"
mkdir -p "$B"
B=$(cd "$B" && pwd)
src=$ROOT/dist/brick/portlibs-source.tar.xz
sum=$(sha256sum "$src" | cut -d' ' -f1)
# the patches in the sources are the ones here
rm -rf "$B/portlibs-source"
tar -xJf "$src" -C "$B" portlibs-source/SDL2-patches
for p in "$ROOT"/res/ports/sdl2/*.patch; do
	cmp -s "$p" "$B/portlibs-source/SDL2-patches/${p##*/}" || { echo "portfit: ${p##*/} isn't the one in portlibs-source" >&2; exit 1; }
done
if [ "$(cat "$B/built" 2> /dev/null)" != "$sum" ]; then
	rm -rf "$B/b"
	tar -xJf "$src" -C "$B" portlibs-source/SDL2
	( cd "$B/portlibs-source/SDL2"
	  for p in ../SDL2-patches/*; do patch -p1 -s < "$p"; done
	  mkdir "$B/b" && cd "$B/b"
	  "$B/portlibs-source/SDL2/configure" --prefix="$B/i" --enable-video-pvrfb --enable-video-opengles --disable-video-opengl \
		--disable-video-x11 --disable-video-wayland --disable-video-kmsdrm --disable-video-vulkan --disable-audio \
		--disable-dbus --disable-ibus --disable-fcitx --disable-libudev --disable-hidapi --disable-static CFLAGS=-O1
	  make -j"$(nproc)" install ) > "$B/log" 2>&1 || { tail -20 "$B/log" >&2; exit 1; }
	echo "$sum" > "$B/built"
fi
${CC:-cc} -shared -fPIC -Wall -Wextra -o "$B/shim.so" "$ROOT/tools/portfit-shim.c" -ldl -Wl,--no-as-needed -lEGL
${CC:-cc} -Wall -Wextra -I"$B/i/include" -o "$B/portfit" "$ROOT/tools/portfit-check.c" -L"$B/i/lib" -lSDL2 -lGLESv2 -ldl
EGL_PLATFORM=surfaceless SDL_VIDEODRIVER=pvrfb SDL_VIDEO_EGL_DRIVER="$B/shim.so" LD_PRELOAD="$B/shim.so" \
	LD_LIBRARY_PATH="$B/i/lib" "$B/portfit" 2> "$B/said" || { cat "$B/said" >&2; exit 1; }
