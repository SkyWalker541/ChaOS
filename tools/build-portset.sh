#!/bin/sh
# ChaOS: the libraries every port can count on, for the root's /usr/lib,
# where any program finds them whatever its script does to the library path.
#
#   tools/build-portset.sh SYSROOT [CACHE]
#
# Makes dist/brick/portset.tar.xz: usr/lib/*, and Licenses/, each package's
# own copyright file. PortMaster carries its ports and their runtimes and
# expects the rest of the system: NextUI and spruce each ship about a hundred
# libraries with theirs. Until 2.9.2-test ChaOS guessed what each port lacked
# and fetched it from a pack of nine, which missed whatever a game loads
# after it starts (Half-Life's menu) and what PortMaster's own LOVE needs
# (Ship of Harkinian): 199 of the catalog's ports lacked one.
#
#   dist/brick/portset/PACKAGES.txt  Ubuntu's packages, pinned by sha256,
#                                    and which libraries of each are taken
#   FFmpeg 4.4.2                     built here, small: FFmpeg's own decoders
#                                    and nothing outside (LGPL-2.1-or-later);
#                                    Ubuntu's brings sixty libraries more
#
#   ICU 63's data            ICU's own release's, made a library here: VCMI
#                                    (Heroes III) carries the rest of ICU 63
#                                    and expects the system to have this
#
# And a font, with the settings fontconfig finds it by (etc/fonts): the Brick
# has neither, and a port that asks for a font by name (Half-Life's menu) would
# get none.
#
# And two programs ports' scripts call: stat and rsync. And GNU's find, grep,
# tar (with bzip2) and sha256sum, where BusyBox's lack an option ports use:
# find -delete, grep -P, a compressed file given to tar -xf. Those are on the
# path of ports only (usr/lib/chaos-ports/tools, run.sh): the system's own
# scripts keep BusyBox's.
#
# None of them is a library the Brick has: chaos-image.sh refuses one that
# is. Left out on purpose: anything for OpenGL, EGL and GBM (the Brick's are
# its driver's), and libudev, which cost ports their buttons (run.sh).
#
# Needs aarch64-linux-gnu-gcc, dpkg-deb, curl, python3 and make. The network,
# unless CACHE has every file already.
set -e
SYSROOT=$(cd "${1:?usage: $0 SYSROOT [CACHE]}" && pwd)
ROOT=$(cd "$(dirname "$0")/.." && pwd)
P=$ROOT/dist/brick/portset
CACHE=${2:-${TMPDIR:-/tmp}/portset-cache}
mkdir -p "$CACHE"
CACHE=$(cd "$CACHE" && pwd)
W=$(mktemp -d)
trap 'rm -rf "$W"' EXIT
O=$W/out
mkdir -p "$O/usr/lib" "$O/Licenses" "$W/x"

# FILE SHA256 URL: in CACHE, checked
get() {
	if [ ! -f "$CACHE/$1" ] || ! echo "$2  $CACHE/$1" | sha256sum -c - > /dev/null 2>&1; then
		curl -fsSL --retry 3 -o "$CACHE/$1.part" "$3"
		echo "$2  $CACHE/$1.part" | sha256sum -c - > /dev/null || { echo "$1 isn't the file it should be" >&2; exit 1; }
		mv "$CACHE/$1.part" "$CACHE/$1"
	fi
}

grep -v '^#' "$P/PACKAGES.txt" > "$W/packages"
while read -r pkg ver sum url libs; do
	f=${url##*/}
	get "$f" "$sum" "$url"
	d=$W/x/$pkg
	dpkg-deb -x "$CACHE/$f" "$d"
	[ "$libs" = - ] && continue
	for l in $(echo "$libs" | tr , ' '); do
		case "$l" in
		bin:*)	mkdir -p "$O/usr/bin"
			at=$(find "$d" -path "*/bin/${l#bin:}" | head -1)
			[ -n "$at" ] || { echo "$pkg has no ${l#bin:}" >&2; exit 1; }
			install -m 755 "$at" "$O/usr/bin/${l#bin:}"
			continue ;;
		tool:*)	mkdir -p "$O/usr/lib/chaos-ports/tools"
			at=$(find "$d" -path "*/bin/${l#tool:}" | head -1)
			[ -n "$at" ] || { echo "$pkg has no ${l#tool:}" >&2; exit 1; }
			install -m 755 "$at" "$O/usr/lib/chaos-ports/tools/${l#tool:}"
			continue ;;
		font:*)	mkdir -p "$O/usr/share/fonts"
			at=$(find "$d" -name "${l#font:}" | head -1)
			[ -n "$at" ] || { echo "$pkg has no ${l#font:}" >&2; exit 1; }
			install -m 644 "$at" "$O/usr/share/fonts/${l#font:}"
			continue ;;
		esac
		at=$(find "$d" -name "$l" | head -1)
		[ -n "$at" ] || { echo "$pkg has no $l" >&2; exit 1; }
		# under the one name programs ask for, no links beside it
		cp -L "$at" "$O/usr/lib/$l"
	done
done < "$W/packages"
# each one's copyright file, some of them another package's by a link; and
# the licenses' own texts, which those name (/usr/share/common-licenses)
while read -r pkg ver sum url libs; do
	[ "$libs" = - ] && continue
	c=$W/x/$pkg/usr/share/doc/$pkg
	[ -L "$c" ] && c=$W/x/$(readlink "$c")/usr/share/doc/$(readlink "$c")
	[ -f "$c/copyright" ] || c=$W/x/$pkg/usr/share/doc/$pkg
	if [ -L "$c/copyright" ]; then
		o=$(basename "$(dirname "$(readlink "$c/copyright")")")
		c=$W/x/$o/usr/share/doc/$o
	fi
	cp "$c/copyright" "$O/Licenses/$pkg.txt"
done < "$W/packages"
mkdir "$O/Licenses/common-licenses"
cp -L "$W/x/base-files/usr/share/common-licenses/"* "$O/Licenses/common-licenses/"

# Any font asked for gets one of these, and what fontconfig remembers of them
# goes to memory: the root is read-only
mkdir -p "$O/etc/fonts"
cat > "$O/etc/fonts/fonts.conf" <<EOT
<?xml version="1.0"?>
<!DOCTYPE fontconfig SYSTEM "fonts.dtd">
<!-- ChaOS: fonts for ports (tools/build-portset.sh) -->
<fontconfig>
	<dir>/usr/share/fonts</dir>
	<dir prefix="xdg">fonts</dir>
	<cachedir>/tmp/fontconfig</cachedir>
	<alias><family>sans-serif</family><prefer><family>DejaVu Sans</family></prefer></alias>
	<alias><family>serif</family><prefer><family>DejaVu Sans</family></prefer></alias>
	<alias><family>monospace</family><prefer><family>DejaVu Sans Mono</family></prefer></alias>
	<match target="pattern">
		<edit name="family" mode="append_last"><string>DejaVu Sans</string></edit>
	</match>
</fontconfig>
EOT

# ICU 63's data, as ICU's build makes a library of it: the file, whole, under
# one name
set -- $(grep '/icu4c-63_2-src.tgz$' "$P/SOURCES.txt")
get "${3##*/}" "$1" "$3"
tar -xf "$CACHE/${3##*/}" -C "$W" icu/source/data/in/icudt63l.dat icu/LICENSE
cat > "$W/icudt63.S" <<EOT
	.section .rodata
	.global icudt63_dat
	.type icudt63_dat, %object
	.balign 16
icudt63_dat:
	.incbin "$W/icu/source/data/in/icudt63l.dat"
	.size icudt63_dat, .-icudt63_dat
	.section .note.GNU-stack,"",%progbits
EOT
aarch64-linux-gnu-gcc -shared -nostdlib -Wl,-soname,libicudata.so.63 -o "$O/usr/lib/libicudata.so.63" "$W/icudt63.S"
cp "$W/icu/LICENSE" "$O/Licenses/icu-63.txt"

# FFmpeg 4: libavcodec.so.58 and its family
set -- $(grep '/ffmpeg_4.4.2.orig.tar.xz$' "$P/SOURCES.txt")
get "${3##*/}" "$1" "$3"
mkdir "$W/ff"
tar -xf "$CACHE/${3##*/}" -C "$W/ff" --strip-components=1
( cd "$W/ff"
  ./configure --prefix=/usr --libdir=/usr/lib --enable-cross-compile --target-os=linux --arch=aarch64 \
	--cross-prefix=aarch64-linux-gnu- --sysroot="$SYSROOT" --enable-shared --disable-static \
	--disable-programs --disable-doc --disable-debug --disable-autodetect --enable-pthreads \
	--disable-avdevice --disable-avfilter --disable-postproc --disable-network \
	--disable-encoders --disable-muxers --disable-hwaccels \
	--extra-cflags=-ffile-prefix-map="$W/ff"=ffmpeg > "$W/ff.log" 2>&1 || { tail -20 "$W/ff.log" >&2; exit 1; }
  make -j"$(nproc)" >> "$W/ff.log" 2>&1 || { tail -30 "$W/ff.log" >&2; exit 1; }
  make DESTDIR="$W/ffi" install-libs >> "$W/ff.log" 2>&1 )
for l in libavcodec.so.58 libavformat.so.58 libavutil.so.56 libswresample.so.3 libswscale.so.5; do
	cp -L "$W/ffi/usr/lib/$l" "$O/usr/lib/$l"
done
cat "$W/ff/LICENSE.md" "$W/ff/COPYING.LGPLv2.1" > "$O/Licenses/ffmpeg-4.4.2.txt"

find "$O/usr/lib" "$O/etc" "$O/Licenses" -type f -exec chmod 644 {} +
chmod 755 "$O/usr/lib/chaos-ports/tools/"*
for l in $(find "$O/usr/lib" -type f); do
	aarch64-linux-gnu-strip --strip-unneeded "$l"
	[ "$(od -An -tx1 -j18 -N1 "$l" | tr -d ' ')" = b7 ] || { echo "$l isn't 64-bit ARM" >&2; exit 1; }
done
tar -C "$O" --sort=name --owner=0 --group=0 --numeric-owner --mtime='2026-12-23 00:00Z' -cf - Licenses etc usr |
	xz -9e -T1 > "$ROOT/dist/brick/portset.tar.xz"
echo "$(ls "$O/usr/lib" | wc -l) libraries, $(du -sm "$O/usr/lib" | cut -f1) MB, $(($(stat -c%s "$ROOT/dist/brick/portset.tar.xz") / 1000000)) MB packed"
