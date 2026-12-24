#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# ChaOS: what a 32-bit port needs, for the root: dist/brick/armhf.tar.xz.
#
#   tools/build-armhf.sh SYSROOT [CACHE]
#
# About two hundred of PortMaster's ports have a 32-bit program alone (186 of
# them GameMaker games). The Brick's kernel runs those, and its system had
# nothing for them: no C library, and a graphics driver that is 64-bit only.
#
#   lib/ld-linux-armhf.so.3 and usr/lib/arm-linux-gnueabihf/
#       where a 32-bit program looks by itself, so a port's script needs
#       nothing changed, and where no 64-bit one looks:
#     Ubuntu 20.04's C library and the libraries such ports ask for
#                       (dist/brick/portset/PACKAGES32.txt, pinned)
#     SDL2, SDL2_mixer  ChaOS's for ports (portlibs-source, its patches), 32-bit
#     libEGL, libGLESv2 tools/gl32: they hand each call to a 64-bit helper
#     libasound         alsa-lib 1.2.2 as Ubuntu patches it, reading settings
#                       of its own (usr/share/alsa32), and tools/snd32's device
#   usr/lib/chaos-ports/gl32, snd32
#       the 64-bit halves of those two, on the Brick's own driver and mixer
#
# Needs aarch64-linux-gnu-gcc, arm-linux-gnueabihf-gcc, dpkg-deb, curl, python3,
# autoconf and make. The network, unless CACHE (build-portset.sh's) has it all.
set -e
SYSROOT=$(cd "${1:?usage: $0 SYSROOT [CACHE]}" && pwd)
ROOT=$(cd "$(dirname "$0")/.." && pwd)
P=$ROOT/dist/brick/portset
CACHE=${2:-${TMPDIR:-/tmp}/portset-cache}
mkdir -p "$CACHE"
CACHE=$(cd "$CACHE" && pwd)
W=$(mktemp -d)
trap 'rm -rf "$W"' EXIT
T=arm-linux-gnueabihf
O=$W/out L=$W/out/usr/lib/$T S=$W/sys
mkdir -p "$L" "$O/lib" "$O/usr/lib/chaos-ports" "$O/usr/share/alsa32" "$O/Licenses" "$W/x" "$W/gen" "$S/lib/$T" "$S/usr/lib/$T"

get() {      # FILE SHA256 URL: in CACHE, checked
	if [ ! -f "$CACHE/$1" ] || ! echo "$2  $CACHE/$1" | sha256sum -c - > /dev/null 2>&1; then
		curl -fsSL --retry 3 -o "$CACHE/$1.part" "$3"
		echo "$2  $CACHE/$1.part" | sha256sum -c - > /dev/null || { echo "$1 isn't the file it should be" >&2; exit 1; }
		mv "$CACHE/$1.part" "$CACHE/$1"
	fi
}
grep -v '^#' "$P/PACKAGES32.txt" > "$W/packages"
while read -r pkg ver sum url libs; do
	get "${url##*/}" "$sum" "$url"
	dpkg-deb -x "$CACHE/${url##*/}" "$W/x/$pkg" 2> /dev/null
	[ "$libs" = - ] && continue
	for l in $(echo "$libs" | tr , ' '); do
		at=$(find "$W/x/$pkg" -name "$l" | head -1)
		[ -n "$at" ] || { echo "$pkg has no $l" >&2; exit 1; }
		case "$l" in
		ld-linux*) cp -L "$at" "$O/lib/$l" ;;
		*) cp -L "$at" "$L/$l" ;;
		esac
	done
	c=$W/x/$pkg/usr/share/doc/$pkg
	[ -f "$c/copyright" ] || c=$W/x/gcc-10-base/usr/share/doc/gcc-10-base
	cp "$c/copyright" "$O/Licenses/$pkg.txt"
done < "$W/packages"
mkdir "$O/Licenses/common-licenses"
cp -L "$W/x/base-files/usr/share/common-licenses/"* "$O/Licenses/common-licenses/"

# To build with: that C library's own headers and start files, and nothing of
# the compiler's, whose C library is newer than the one that runs. The links
# made here: dpkg-deb's may point out of the folder.
for p in libc6-dev linux-libc-dev libcrypt-dev; do cp -a "$W/x/$p/usr" "$S/"; done
cp -a "$L/." "$S/lib/$T/"
cp "$O/lib/ld-linux-armhf.so.3" "$S/lib/$T/"
for l in libc_nonshared.a crt1.o; do [ -f "$S/usr/lib/$T/$l" ] || { echo "no $l in libc6-dev" >&2; exit 1; }; done
for l in dl:2 m:6 pthread:0 rt:1; do ln -sfn "../../../lib/$T/lib${l%:*}.so.${l#*:}" "$S/usr/lib/$T/lib${l%:*}.so"; done
cat > "$W/cc" <<EOT
#!/bin/sh
exec $T-gcc --sysroot="$S" -march=armv7-a -mfpu=neon-vfpv4 -nostdinc -isystem "$($T-gcc -print-file-name=include)" \\
	-isystem "$S/usr/include/$T" -isystem "$S/usr/include" -B"$S/usr/lib/$T/" -L"$S/lib/$T" -L"$S/usr/lib/$T" \\
	-Wl,-rpath-link,"$S/lib/$T" -ffile-prefix-map="$W"=. "\$@"
EOT
chmod +x "$W/cc"

# ALSA: Ubuntu's source and patches, told where its own settings are, and by
# a variable of its own, as the 64-bit ports' names plugins it can't load
src() { grep "/$1\$" "$P/SOURCES.txt" | while read -r sum size url; do get "$1" "$sum" "$url"; done; }
V=1.2.2
src "alsa-lib_$V.orig.tar.bz2"
src "alsa-lib_$V-2.1ubuntu2.5.debian.tar.xz"
mkdir "$W/alsa"
tar -xf "$CACHE/alsa-lib_$V.orig.tar.bz2" -C "$W/alsa" --strip-components=1
tar -xf "$CACHE/alsa-lib_$V-2.1ubuntu2.5.debian.tar.xz" -C "$W/alsa"
( cd "$W/alsa"
  grep -v '^#' debian/patches/series | while read -r p; do [ -z "$p" ] || patch -p1 -s < "debian/patches/$p"; done
  sed -i 's/"ALSA_CONFIG_PATH"/"CHAOS_ALSA32_CONFIG_PATH"/' src/conf.c
  grep -q '"CHAOS_ALSA32_CONFIG_PATH"' src/conf.c
  ./configure --host=$T --prefix=/usr --libdir=/usr/lib/$T --with-configdir=/usr/share/alsa32 \
	--with-plugindir=/usr/lib/$T --disable-python --disable-aload --disable-topology --disable-ucm \
	CC="$W/cc" CFLAGS=-O2 && make -j"$(nproc)" ) > "$W/alsa.log" 2>&1 || { tail -20 "$W/alsa.log" >&2; exit 1; }
cp -L "$W/alsa/src/.libs/libasound.so.2" "$L/"
cp "$W/alsa/COPYING" "$O/Licenses/alsa-lib.txt"
cp "$L/libasound.so.2" "$S/usr/lib/$T/"
ln -sfn libasound.so.2 "$S/usr/lib/$T/libasound.so"
mkdir -p "$W/ainc/alsa/sound"
cp "$W/alsa/include/"*.h "$W/ainc/alsa/"
[ ! -d "$W/alsa/include/sound/uapi" ] || cp -r "$W/alsa/include/sound/uapi" "$W/ainc/alsa/sound/"
cp "$ROOT/tools/snd32/alsa.conf" "$O/usr/share/alsa32/"
"$W/cc" -O2 -Wall -Wextra -fPIC -shared -I"$ROOT/tools/snd32" -isystem "$W/ainc" \
	-o "$L/libasound_module_pcm_chaos32.so" "$ROOT/tools/snd32/plugin.c" -lasound
echo "built ALSA"

# EGL and OpenGL ES, and the helper. Each name a program may open is a file of
# its own with nothing in it but that it needs the one library (an object in
# it, for the mark of its kind the loader looks for)
python3 "$ROOT/tools/gl32/gen.py" "$W/gen"
tar -xJf "$ROOT/dist/brick/portlibs-source.tar.xz" -C "$W" portlibs-source/SDL2 portlibs-source/SDL2-patches \
	portlibs-source/SDL_mixer portlibs-source/libmodplug
mkdir -p "$W/modinc/libmodplug"
cp "$W/portlibs-source/libmodplug/src/modplug.h" "$W/modinc/libmodplug/"
mkdir "$W/inc"
cp -r "$W/portlibs-source/SDL2/src/video/khronos/EGL" "$W/portlibs-source/SDL2/src/video/khronos/GLES2" \
	"$W/portlibs-source/SDL2/src/video/khronos/KHR" "$W/inc/"
"$W/cc" -O2 -Wall -Wextra -fPIC -shared -fvisibility=hidden -isystem "$W/inc" -I"$W/gen" -I"$ROOT/tools/gl32" \
	-Wl,-soname,libchaos-gl32.so -o "$L/libchaos-gl32.so" "$ROOT/tools/gl32/client.c" -lpthread
echo 'extern int chaos_gl32;' > "$W/name.c"
for l in libEGL.so.1 libGLESv2.so.2; do
	"$W/cc" -shared -fPIC -nostdlib -Wl,-soname,$l -Wl,--no-as-needed -o "$L/$l" "$W/name.c" "$L/libchaos-gl32.so"
	ln -s $l "$L/${l%.*}"
done
a64() { aarch64-linux-gnu-gcc --sysroot="$SYSROOT" -O2 -Wall -Wextra -ffile-prefix-map="$ROOT"=. "$@"; }
a64 -isystem "$W/inc" -I"$W/gen" -I"$ROOT/tools/gl32" -o "$O/usr/lib/chaos-ports/gl32" "$ROOT/tools/gl32/server.c" -ldl -lpthread
a64 -I"$ROOT/tools/snd32" -o "$O/usr/lib/chaos-ports/snd32" "$ROOT/tools/snd32/player.c" -lasound -lm
echo "built gl32 and snd32"

# SDL2: ChaOS's for ports, the same sources and patches (build-portlibs.sh says
# what each is for), drawing through the libEGL above
( cd "$W/portlibs-source/SDL2"
  for p in "$W"/portlibs-source/SDL2-patches/*; do patch -p1 -s < "$p"; done
  mkdir "$W/b-sdl" && cd "$W/b-sdl"
  "$W/portlibs-source/SDL2/configure" --host=$T --prefix=/usr CC="$W/cc -isystem $W/inc -isystem $W/ainc" CXX=false CFLAGS=-O2 \
	--enable-video-pvrfb --enable-video-opengles --disable-video-opengl --disable-video-x11 \
	--disable-video-wayland --disable-video-kmsdrm --disable-video-directfb --disable-video-vulkan \
	--disable-video-rpi --disable-video-vivante --enable-alsa --disable-alsatest --disable-pulseaudio \
	--disable-pipewire --disable-jack --disable-sndio --disable-esd --disable-arts --disable-nas \
	--disable-dbus --disable-ibus --disable-fcitx --disable-libudev --disable-hidapi --disable-rpath \
	--disable-static && make -j"$(nproc)" ) > "$W/sdl.log" 2>&1 || { tail -20 "$W/sdl.log" >&2; exit 1; }
cp -L "$W/b-sdl/build/.libs/libSDL2-2.0.so.0" "$L/"
grep -qa 'libasound.so.2' "$L/libSDL2-2.0.so.0" || { echo "SDL2 was built without ALSA" >&2; exit 1; }
cp "$W/portlibs-source/SDL2/LICENSE.txt" "$O/Licenses/SDL2.txt"
echo "built SDL2"

# SDL2_mixer, from portlibs-source too: Ubuntu's asks for FluidSynth, and that
# for PulseAudio's, JACK's and GLib's libraries. Its own decoders (Ogg Vorbis,
# FLAC, MP3), and libmodplug for modules. No port's own program asks for it,
# SDL2_ttf or Vorbis by name: box86 opens them for the PC games it runs.
M=$W/portlibs-source/SDL_mixer
"$W/cc" -O2 -fPIC -shared -DMUSIC_WAV -DMUSIC_OGG -DOGG_USE_STB -DMUSIC_FLAC_DRFLAC -DMUSIC_MP3_MINIMP3 -DMUSIC_MOD_MODPLUG \
	-isystem "$W/b-sdl/include" -isystem "$W/portlibs-source/SDL2/include" -isystem "$W/modinc" \
	-I"$M/include" -I"$M/src" -I"$M/src/codecs" -Wl,-soname,libSDL2_mixer-2.0.so.0 -Wl,-z,defs \
	-o "$L/libSDL2_mixer-2.0.so.0" "$M"/src/*.c "$M"/src/codecs/*.c "$L/libSDL2-2.0.so.0" "$L/libmodplug.so.1" -lm
cp "$M/LICENSE.txt" "$O/Licenses/SDL2_mixer.txt"
echo "built SDL2_mixer"

find "$O" -type f -exec chmod 644 {} +
chmod 755 "$O/lib/ld-linux-armhf.so.3" "$O/usr/lib/chaos-ports/gl32" "$O/usr/lib/chaos-ports/snd32"
for l in "$L"/*; do [ -L "$l" ] || $T-strip --strip-unneeded "$l"; done
aarch64-linux-gnu-strip "$O/usr/lib/chaos-ports/gl32" "$O/usr/lib/chaos-ports/snd32"
# nothing asks for a C library newer than the one here
for l in "$L"/*; do
	v=$($T-readelf -V "$l" 2> /dev/null | sed -n 's/.*Name: GLIBC_2\.\([0-9]*\).*/\1/p' | sort -n | tail -1)
	[ "${v:-0}" -le 31 ] || { echo "$l needs glibc 2.$v" >&2; exit 1; }
done
tar -C "$O" --sort=name --owner=0 --group=0 --numeric-owner --mtime='2026-12-23 00:00Z' -cf - Licenses lib usr |
	xz -9e > "$ROOT/dist/brick/armhf.tar.xz"
echo "$(ls "$L" | wc -l) files, $(du -sm "$O/usr" | cut -f1) MB, $(du -m "$ROOT/dist/brick/armhf.tar.xz" | cut -f1) MB packed"
