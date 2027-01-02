#!/bin/sh
# Build Beetle SuperGrafx for the Brick: dist/brick/mednafen_supergrafx_libretro.so,
# and its source beside it, which the sources archive carries
# (tools/chaos-sources.sh). GPL-2.0.
#
# The TurboGrafx's core, Beetle PCE Fast, has no SuperGrafx: its five games
# showed a white screen and nothing more (the maintainer's Daimakaimura,
# 2027-01-01). This is the same emulator with the SuperGrafx in it. It plays
# those games alone (src/gamecore.h, gc_supergrafx); every other TurboGrafx game
# stays on PCE Fast, where its save states are.
#
# ChaOS's own core, as PlayStation's is (tools/build-pcsx.sh), so it is in the
# small updates too. A save state records the core's version: change it for a
# fix, not for the sake of it.
#
# Usage: tools/build-supergrafx.sh SYSROOT
set -e
COMMIT=9c11dcd213a79d57d2c86313971631af801f2cdc
SHA256=fca197ef9112560ada658e77f2f2b3b310654aad28d6925f695859ead66e4c35
SYSROOT=${1:?usage: $0 SYSROOT}
ROOT=$(cd "$(dirname "$0")/.." && pwd)
W=$(mktemp -d)
trap 'rm -rf "$W"' EXIT

git clone -q https://github.com/libretro/beetle-supergrafx-libretro "$W/sgx"
git -C "$W/sgx" checkout -q "$COMMIT"
for p in "$ROOT"/tools/supergrafx/*.patch; do git -C "$W/sgx" apply --index "$p"; done
export SOURCE_DATE_EPOCH=1798761600   # 2027-01-01: the same file from the same source
make -C "$W/sgx" platform=unix GIT_VERSION='" 9c11dcd"' -j"$(nproc)" \
	CC="aarch64-linux-gnu-gcc --sysroot=$SYSROOT -mcpu=cortex-a53 -ffile-prefix-map=$W=." \
	CXX="aarch64-linux-gnu-g++ --sysroot=$SYSROOT -mcpu=cortex-a53 -ffile-prefix-map=$W=." AR=aarch64-linux-gnu-ar > "$W/build.log" 2>&1 \
	|| { tail -20 "$W/build.log" >&2; exit 1; }
aarch64-linux-gnu-strip --strip-unneeded "$W/sgx/mednafen_supergrafx_libretro.so"
GOT=$(sha256sum "$W/sgx/mednafen_supergrafx_libretro.so" | cut -d' ' -f1)
[ "$GOT" = "$SHA256" ] || echo "note: built $GOT, pinned $SHA256 (another compiler?)" >&2
cp "$W/sgx/mednafen_supergrafx_libretro.so" "$ROOT/dist/brick/"
git -C "$W/sgx" archive --format=tar --prefix=beetle-supergrafx-9c11dcd2/ "$(git -C "$W/sgx" write-tree)" \
	| xz -T0 -9 > "$ROOT/dist/brick/supergrafx-source.tar.xz"
echo "mednafen_supergrafx_libretro.so $GOT"
