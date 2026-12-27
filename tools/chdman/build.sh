#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# ChaOS: MAME's chdman alone, static, as dist/brick/chdman is built (from
# dist/brick/chdman-source.tar.xz, or a MAME source tree, mame0273):
#
#   tools/chdman/build.sh <source> <out> [aarch64-linux-gnu-]
set -e
HERE=$(cd "$(dirname "$0")" && pwd); M=$1; OUT=$2; P=$3; B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
CC=${P}gcc; CXX=${P}g++
F="-O2 -DNDEBUG -DCRLF=2 -DLSB_FIRST -DPTR64=1 -DSDLMAME_UNIX -DSDLMAME_LINUX -DOSD_SDL -DFLAC__NO_DLL -DNATIVE_DRC=drcbe_c -ffunction-sections -fdata-sections -w"
I="-I$M/src/osd -I$M/src/lib/util -I$M/3rdparty -I$M/3rdparty/libflac/include -I$M/3rdparty/flac/include -I$M/3rdparty/zlib -I$M/3rdparty/zstd/lib -I$M/3rdparty/lzma/C -I$M/src/osd/sdl -I$M/3rdparty/utf8proc"
n=0
cc() { n=$((n+1)); echo "$*" >> "$B/list"; }
for f in $M/src/tools/chdman.cpp $HERE/glue.cpp $(for u in avhuff aviio bitmap cdrom chd chdcodec corefile corestr coreutil dvdrom flac hashing huffman ioprocs ioprocsfilter md5 path strformat unicode vecstream vbiparse palette; do ls $M/src/lib/util/$u.cpp 2>/dev/null || :; done) \
 $M/src/osd/osdcore.cpp $M/src/osd/osdsync.cpp $M/src/osd/strconv.cpp $M/src/osd/modules/file/posixfile.cpp $M/src/osd/modules/file/posixptty.cpp $M/src/osd/modules/file/posixsocket.cpp; do
	[ -f "$f" ] && cc "$CXX -std=gnu++20 $F -DBARE_BUILD_VERSION=\"0.273\" -DBARE_VCS_REVISION=\"mame0273\" $I -c $f -o $B/$n.o"
done
for f in $M/3rdparty/zlib/adler32.c $M/3rdparty/zlib/crc32.c $M/3rdparty/zlib/deflate.c $M/3rdparty/zlib/inf*.c $M/3rdparty/zlib/trees.c $M/3rdparty/zlib/zutil.c $M/3rdparty/zlib/compress.c $M/3rdparty/zlib/uncompr.c $M/3rdparty/utf8proc/utf8proc.c \
 $(for l in Alloc CpuArch LzFind LzFindMt LzFindOpt LzmaDec LzmaEnc Threads; do echo $M/3rdparty/lzma/C/$l.c; done) $M/3rdparty/zstd/lib/common/*.c $M/3rdparty/zstd/lib/compress/*.c $M/3rdparty/zstd/lib/decompress/*.c; do
	cc "$CC $F -DZSTD_DISABLE_ASM -DUTF8PROC_STATIC $I -c $f -o $B/$n.o"
done
for f in $(ls $M/3rdparty/flac/src/libFLAC/*.c $M/3rdparty/libflac/src/libFLAC/*.c 2>/dev/null | grep -v 'ogg\|windows'); do
	D=$(dirname $f); cc "$CC $F -DHAVE_CONFIG_H=0 -DPACKAGE_VERSION=\"1.4\" -DFLAC__HAS_OGG=0 -DHAVE_LROUND -DHAVE_INTTYPES_H -DHAVE_STDINT_H -DHAVE_FSEEKO -DCPU_IS_LITTLE_ENDIAN=1 -I$D/include -I$D/../../include $I -c $f -o $B/$n.o"
done
sed 's/"0.273"/\\"0.273\\"/;s/"mame0273"/\\"mame0273\\"/;s/"1.4"/\\"1.4\\"/' "$B/list" | xargs -P 4 -I{} sh -c '{} || exit 255'
$CXX -static -Wl,--gc-sections -o "$OUT" $B/*.o -lpthread -lutil
${P}strip "$OUT"; ls -la "$OUT"
