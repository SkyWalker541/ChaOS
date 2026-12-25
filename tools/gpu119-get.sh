#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# ChaOS: the closed half of the GPU driver for Dreamcast games, put into the
# image's root as it is made: Imagination's DDK 1.19@6345021 libraries and
# firmware, as TrimUI's firmware has them. Never in this repository: fetched
# from where they are published, one commit, each checked by its sha256
# (tools/gpu119-check.sh after).
#
#   tools/gpu119-get.sh ROOT      GPU119_CACHE: kept there, and used from there
set -e
N=$1/usr/lib/chaos-gpu
U=https://raw.githubusercontent.com/knulli-cfw/ge8300-drivers/3213ecb88a9e9c6813a7a6aafe78da1f055aa050/fbdev/glibc/lib64
K=${GPU119_CACHE:-}
mkdir -p "$N/firmware"
for f in libVK_IMG.so.1 libsrv_um.so libufwriter.so libusc.so libvulkan.so.1 \
         firmware/rgx.fw.22.102.54.38 firmware/rgx.sh.22.102.54.38; do
	if [ -n "$K" ] && [ -s "$K/$f" ]; then cp "$K/$f" "$N/$f"
	else
		curl -fsSL --retry 4 --retry-delay 3 -o "$N/$f" "$U/$f"
		[ -z "$K" ] || { mkdir -p "$K/firmware"; cp "$N/$f" "$K/$f"; }
	fi
	chmod 644 "$N/$f"
done
chmod 755 "$N"/*.so*
ln -sf libVK_IMG.so.1 "$N/libVK_IMG.so"
