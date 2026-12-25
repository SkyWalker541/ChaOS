#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
#
# ChaOS: Deadcast for the Brick (src/dreamcast.h), from dist/brick/
# deadcast-source.tar.xz: tyrannotorus's Deadcast 1.3.5 (7e62070) with
# tools/deadcast/chaos.patch already in it.
#
#   tools/build-deadcast.sh SOURCE BUILD_DIR VULKAN_HEADERS SYSROOT
#
# VULKAN_HEADERS: github.com/KhronosGroup/Vulkan-Headers v1.4.321.
# SYSROOT: tools/fixtures/brick-sysroot, unpacked. Needs clang and lld 18,
# cmake, ninja, glslang, g++-aarch64-linux-gnu, and libbluetooth-dev's
# headers in BLUETOOTH (default /usr/include).
set -e
S=$(cd "$1" && pwd) B=$2 VK=$(cd "$3" && pwd) R=$(cd "$4" && pwd)
H=$(cd "$(dirname "$0")/deadcast" && pwd)
mkdir -p "$B/include"; cp -r "${BLUETOOTH:-/usr/include}/bluetooth" "$B/include/"; B=$(cd "$B" && pwd); NET=$B/net
export DEADCAST_INCLUDE="$B/include"
export PKG_CONFIG_LIBDIR="$R/lib/pkgconfig"
D="-G Ninja -DCMAKE_TOOLCHAIN_FILE=$H/brick.cmake -DCHAOS_SYSROOT=$R -DCMAKE_BUILD_TYPE=Release"
CF="-O2 -DNDEBUG -ffile-prefix-map=$S=. -ffile-prefix-map=$B=."
cmake -S "$S/core/deps/mbedtls" -B "$B/mbedtls" $D -DCMAKE_INSTALL_PREFIX="$NET" -DCMAKE_C_FLAGS_RELEASE="$CF" \
	-DENABLE_PROGRAMS=OFF -DENABLE_TESTING=OFF > "$B/mbedtls.log"
ninja -C "$B/mbedtls" install >> "$B/mbedtls.log"
OFF=
for f in ALTSVC AWS COOKIES DICT DOH FILE FTP GOPHER HSTS IMAP IPFS LDAP LDAPS MQTT NETRC POP3 RTSP SMTP TELNET TFTP WEBSOCKETS KERBEROS_AUTH NEGOTIATE_AUTH; do
	OFF="$OFF -DCURL_DISABLE_$f=ON"
done
cmake -S "$S/core/deps/curl" -B "$B/curl" $D -DCMAKE_INSTALL_PREFIX="$NET" -DCMAKE_C_FLAGS_RELEASE="$CF" $OFF \
	-DBUILD_SHARED_LIBS=OFF -DBUILD_STATIC_LIBS=ON -DBUILD_CURL_EXE=OFF -DBUILD_TESTING=OFF -DBUILD_LIBCURL_DOCS=OFF \
	-DBUILD_MISC_DOCS=OFF -DENABLE_CURL_MANUAL=OFF -DBUILD_EXAMPLES=OFF -DCURL_USE_PKGCONFIG=OFF -DCURL_ENABLE_SSL=ON \
	-DCURL_USE_MBEDTLS=ON -DCURL_USE_OPENSSL=OFF -DCURL_USE_LIBPSL=OFF -DCURL_USE_LIBSSH2=OFF -DCURL_USE_LIBSSH=OFF \
	-DCURL_USE_GSSAPI=OFF -DUSE_NGHTTP2=OFF -DUSE_LIBIDN2=OFF -DCURL_BROTLI=OFF -DCURL_ZSTD=OFF -DCURL_ZLIB=OFF \
	-DENABLE_ARES=OFF -DUSE_HTTPSRR=OFF -DUSE_ECH=OFF -DCURL_CA_BUNDLE=none -DCURL_CA_PATH=none -DCURL_DISABLE_CA_SEARCH=ON \
	-DMBEDTLS_INCLUDE_DIR="$NET/include" -DMBEDTLS_LIBRARY="$NET/lib/libmbedtls.a" \
	-DMBEDX509_LIBRARY="$NET/lib/libmbedx509.a" -DMBEDCRYPTO_LIBRARY="$NET/lib/libtfpsacrypto.a" > "$B/curl.log"
ninja -C "$B/curl" install >> "$B/curl.log"
F="-O3 -DNDEBUG -fno-stack-protector -gline-tables-only -fdebug-info-for-profiling -fprofile-sample-use=$S/shell/brick/deadcast.prof -ffile-prefix-map=$B=."
cmake -S "$S" -B "$B/deadcast" $D -DCMAKE_C_FLAGS_RELEASE="$F" -DCMAKE_CXX_FLAGS_RELEASE="$F" -DCMAKE_SKIP_RPATH=ON \
	-DDEADCAST_VULKAN_INCLUDE="$VK/include" -DUSE_HOST_SDL=ON -DSDL2_DIR="$R/lib/cmake/SDL2" \
	-Dtinycmmc_DIR="$S/shell/brick/cmake/tinycmmc" -DUSE_HOST_LIBZIP=OFF -DFT_DISABLE_PNG=ON -DWITH_SYSTEM_ZSTD=OFF \
	-DUSE_BREAKPAD=OFF -DUSE_PULSEAUDIO=OFF -DUSE_LIBAO=OFF -DUSE_OPENMP=OFF -DUSE_DREAMLINK=OFF -DUSE_ICE=OFF \
	-DDEADCAST_NET_PREFIX="$NET" > "$B/deadcast.log"
ninja -C "$B/deadcast" deadcast
llvm-strip -o "$B/deadcast.stripped" "$B/deadcast/deadcast" 2>/dev/null || aarch64-linux-gnu-strip -o "$B/deadcast.stripped" "$B/deadcast/deadcast"
