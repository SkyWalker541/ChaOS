#!/bin/sh
# The source of everything in a ChaOS card image, as one tar beside it.
#
#   tools/chaos-sources.sh TortOS-v<base>-brick-sources.tar OUT.tar
#
# The image is TortOS's with ChaOS's launcher, emulator, overlays, boot frames
# and web page in it, so its source is TortOS's sources archive for the same
# release (plastron, the Linux kernel, Buildroot's packages, TortOS), as
# TortOS publishes it, plus ChaOS's (this repository at HEAD) and
# ChaOS-diatom's (dist/brick/ChaOS-diatom-source.tar.gz, the commit the
# shipped diatom was built from), and bash's (dist/brick/bash-source.tar.xz).
set -e
TORTOS_SRC=$1 OUT=$2
ROOT=$(cd "$(dirname "$0")/.." && pwd)
[ -f "$TORTOS_SRC" ] && [ -n "$OUT" ] || { echo "usage: $0 TortOS-brick-sources.tar OUT.tar" >&2; exit 2; }
V=$(tr -d ' \n' < "$ROOT/CHAOS_VERSION")
BASE=$(tr -d ' \n' < "$ROOT/TORTOS_BASE")
W=$(mktemp -d)
trap 'rm -rf "$W"' EXIT
S=$W/ChaOS-v$V-brick-sources
mkdir -p "$S"

ln -s "$(cd "$(dirname "$TORTOS_SRC")" && pwd)/$(basename "$TORTOS_SRC")" "$S/TortOS-v$BASE-brick-sources.tar"
git -C "$ROOT" archive --format=tar.gz --prefix=ChaOS/ HEAD > "$S/ChaOS-source.tar.gz"
cp "$ROOT/dist/brick/ChaOS-diatom-source.tar.gz" "$S/"
cp "$ROOT/dist/brick/bash-source.tar.xz" "$S/"
cp "$ROOT/dist/brick/portlibs-source.tar.xz" "$S/"
# the rest of the port libraries' (dist/brick/portset/SOURCES.txt), as each
# project and Ubuntu publish them, checked: about 390 MB, so fetched here, once
# per release, and not kept in the repository. PORTSET_SRC: where they are
# already, or are to be kept.
P=${PORTSET_SRC:-$W/portset-src}
mkdir -p "$P" "$S/portset"
grep -v '^#' "$ROOT/dist/brick/portset/SOURCES.txt" | while read -r sum size url; do
	f=$P/${url##*/}
	if ! echo "$sum  $f" | sha256sum -c - > /dev/null 2>&1; then
		curl -fsSL --retry 4 --retry-delay 3 -o "$f" "$url"
		echo "$sum  $f" | sha256sum -c - > /dev/null || { echo "$url isn't the source it should be" >&2; exit 1; }
	fi
	ln -s "$(cd "$P" && pwd)/${url##*/}" "$S/portset/${url##*/}"
done || exit 1
cp "$ROOT/dist/brick/portset/PACKAGES.txt" "$ROOT/dist/brick/portset/PACKAGES32.txt" "$ROOT/dist/brick/portset/SOURCES.txt" "$S/portset/"
cp "$ROOT/dist/brick/unsquashfs-source.tar.xz" "$S/"
cp "$ROOT/dist/brick/chdman-source.tar.xz" "$S/"
cp "$ROOT/dist/brick/pcsx_rearmed-source.tar.xz" "$S/"
cp "$ROOT/dist/brick/supergrafx-source.tar.xz" "$S/"
cp "$ROOT/dist/brick/deadcast-source.tar.xz" "$ROOT/dist/brick/gpu119-source.tar.xz" \
   "$ROOT/tools/deadcast/gpu-km-dc-bridge-layout.patch" "$ROOT/tools/deadcast/gpu-km-dc-bridge-destroy.patch" \
   "$ROOT/tools/deadcast/gpu-km-power.patch" "$S/"
cat > "$S/README.txt" <<EOF
ChaOS $V for the TrimUI Brick: the source of everything in its card image.

  TortOS-v$BASE-brick-sources.tar
      TortOS $BASE's own sources archive, unchanged, from
      https://github.com/ericreinsmidt/TortOS/releases/tag/v$BASE
      ChaOS's image is TortOS $BASE's with the parts below swapped in, so
      everything else in it (plastron, the Linux kernel, Buildroot's
      packages, the TortOS launcher it started from) is built from this.

  ChaOS-source.tar.gz
      ChaOS, at $(git -C "$ROOT" rev-parse --short HEAD): the launcher
      (tortos.elf), the web page, the overlays, the boot animation, and
      tools/chaos-image.sh, which makes the image. GPL-3.0-or-later.
      https://github.com/SkyWalker541/ChaOS

  ChaOS-diatom-source.tar.gz
      ChaOS-diatom, the emulator (diatom), with rewind and its shaders: PT
      SkyWalker541 and Smooth (MIT), crt-lottes-fast, lcd3x, Scanlines, Dot
      and Sharp Pixels (public domain).
      MPL-2.0. https://github.com/SkyWalker541/ChaOS-diatom

  bash-source.tar.xz
      GNU bash 5.1.16, unchanged, which ChaOS adds to the root as /bin/bash
      for ports (tools/build-bash.sh builds it). GPL-3.0-or-later.
      https://www.gnu.org/software/bash/

  portlibs-source.tar.xz
      The libraries ChaOS adds to the root's /usr/lib for ports, each
      project's own source (SOURCES.txt says from where, at which commit):
      OpenAL Soft, mpg123 and libsndfile (LGPL-2.1), Ogg, Vorbis, FLAC,
      Opus, opusfile and Speex (BSD-3-Clause), bzip2, Zstandard (BSD),
      libmodplug (public domain), FluidSynth (LGPL-2.1), SDL2_mixer, SDL2_net,
      SDL2_gfx and SDL2 with its patches (zlib).

  portset/
      The rest of the libraries ChaOS adds to the root's /usr/lib for ports,
      and stat and rsync: Ubuntu's own packages, unchanged, but for FFmpeg
      4.4.2 (LGPL-2.1-or-later) and ICU 63's data (Unicode's license), which
      tools/build-portset.sh builds. And the 32-bit ones for ports whose
      program is 32-bit alone (PACKAGES32.txt; alsa-lib is built from its
      source here by tools/build-armhf.sh, and SDL2 and SDL2_mixer from
      portlibs-source's). ChaOS's own pieces that load inside a game (tools/gl32,
      tools/snd32, chaos-alsafix, chaos-follow) are GPL-3.0-or-later with an
      additional permission under its section 7, at the head of each file, to
      be loaded by any program.
      PACKAGES.txt says which packages, and
      SOURCES.txt where each source here came from. Every license is in the
      image's Licenses/ports.

  unsquashfs-source.tar.xz
      squashfs-tools 4.6.1's unsquashfs (GPL-2.0-or-later), with zlib, XZ
      Utils' liblzma (0BSD), Zstandard and LZ4 (BSD-2-Clause), static, in
      ChaOS/ports/bin: ports' runtimes are unpacked with it where they can't
      be mounted: on the fallback kernel (tools/build-unsquashfs.sh builds it).
      tools/build-portlibs.sh builds them.

  chdman-source.tar.xz
      chdman of MAME 0.273 (BSD-3-Clause; the FLAC, zlib, Zstandard, LZMA
      and utf8proc in it are under their own licenses, all there), static, in
      ChaOS: disc games are made .chd files with it. build.sh builds it.

  supergrafx-source.tar.xz
      Beetle SuperGrafx, the core SuperGrafx games play on
      (mednafen_supergrafx_libretro.so), at libretro/beetle-supergrafx-libretro
      9c11dcd2, with ChaOS's patch (tools/supergrafx; tools/build-supergrafx.sh
      builds it). GPL-2.0. https://github.com/libretro/beetle-supergrafx-libretro
  pcsx_rearmed-source.tar.xz
      PCSX-ReARMed, the PlayStation core (pcsx_rearmed_libretro.so), at
      libretro/pcsx_rearmed 7b0e8f8f, with ChaOS's patches (tools/pcsx;
      tools/build-pcsx.sh builds it). GPL-2.0. https://github.com/libretro/pcsx_rearmed

  deadcast-source.tar.xz
      Deadcast 1.3.5, the Dreamcast emulator, by tyrannotorus, built on
      Flycast by flyinghead, with what is built into it and ChaOS's changes
      (tools/deadcast/chaos.patch; tools/build-deadcast.sh builds it).
      GPL-2.0-or-later. https://github.com/tyrannotorus/emulator-dreamcast-deadcast

  gpu119-source.tar.xz
      The kernel half of the system's PowerVR driver (usr/lib/brick/
      pvrsrvkm.ko and dc_sunxi.ko): Imagination's DDK 1.19@6345021, as
      PocketForge's gpu-km-tsp has it for the A133 (e38d3c7), with two changes
      of ChaOS's (tools/deadcast/gpu-km.patch) in it, and to be put on it
      three more patches, beside it here: ZyperOS's two for the display half
      (gpu-km-dc-bridge-layout.patch, gpu-km-dc-bridge-destroy.patch) and
      ChaOS's gpu-km-power.patch. Built against the kernel here
      as an outside module, CONFIG_DRM_IMG_ROGUE=m PVR_SYSTEM=sunxi_a133.
      MIT or GPL-2.0. https://github.com/pocketforge-os/gpu-km-tsp
      Its other half, the libraries and firmware beside it, is closed:
      Imagination's own, as TrimUI's firmware has them (CREDITS.md).

The licenses are in the image's Licenses/ folder and in each archive.
EOF
tar -chf "$OUT" -C "$W" "ChaOS-v$V-brick-sources"
echo "wrote $OUT"
