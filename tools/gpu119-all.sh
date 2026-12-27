#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# ChaOS: DDK 1.19 as the whole system's GPU driver, in place of TortOS's 1.11
# (since 2.9.6-test; tools/chaos-image.sh): the launcher, ports and PICO-8 on
# it too, and nothing changed for a Dreamcast game (res/deadcast/gpu.sh sees
# usr/lib/chaos-gpu/all). After gpu119-get.sh, which
# has put the Vulkan half in; this puts in the rest:
#
#   usr/lib             EGL and GLES, closed, from the same published commit,
#                       each checked by its sum, as ZyperOS runs them on a Brick
#   usr/lib/brick       pvrsrvkm.ko and dc_sunxi.ko, which init.d/brick loads
#                       (dist/brick/gpu119.tar.xz: gpu119-source.tar.xz with
#                       tools/deadcast/gpu-km-dc-bridge-*.patch, ZyperOS's,
#                       and gpu-km-power.patch)
#   lib/firmware        its firmware
#
#   tools/gpu119-all.sh ROOT      GPU119_CACHE as gpu119-get.sh's
set -e
R=$1 N=$1/usr/lib/chaos-gpu
HERE=$(cd "$(dirname "$0")/.." && pwd)
U=https://raw.githubusercontent.com/knulli-cfw/ge8300-drivers/3213ecb88a9e9c6813a7a6aafe78da1f055aa050/fbdev/glibc/lib64
K=${GPU119_CACHE:-}
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
no() { echo "gpu119-all: $*" >&2; exit 1; }
magic() { strings "$1" | sed -n 's/^vermagic=//p' | head -1; }

[ -s "$N/libsrv_um.so" ] && [ -s "$N/firmware/rgx.sh.22.102.54.38" ] || no "gpu119-get.sh first"
M=$(magic "$R/usr/lib/brick/pvrsrvkm.ko")
while read -r sum f; do
	if [ -n "$K" ] && [ -s "$K/$f" ]; then cp "$K/$f" "$T/$f"
	else
		curl -fsSL --retry 4 --retry-delay 3 -o "$T/$f" "$U/$f" || no "$f couldn't be fetched"
		[ -z "$K" ] || cp "$T/$f" "$K/$f"
	fi
	[ "$(sha256sum < "$T/$f" | cut -d' ' -f1)" = "$sum" ] || no "$f isn't the file it should be"
	[ -f "$R/usr/lib/$f" ] && [ ! -L "$R/usr/lib/$f" ] || no "the root has no $f of its own to replace"
	install -m 755 "$T/$f" "$R/usr/lib/$f"
done <<'S'
cd2a2ce9b2593eb956b974ab90558d0c873de7cf1131f58f6cea7b4fda13b3a1 libEGL.so
e53d41dfdc8f9cf9527f5d9d940a01b11923ac0a391f6d598a7babd35b6e67c3 libGLES_CM.so
95dd6845c2884c74463a84d11aadcff5f390024807da774dc3de0d1deb35d889 libGLESv2.so
fa299ae40cb8e9c52ada73330b1648de9a34c2d83fc38f43f5cf936af720d403 libIMGegl.so
d11b684dd70d0839f78dae8afb3cadf57e86c54aea689eff320407990fe77acd libglslcompiler.so
6313de319dac321e7b7e272525e3cbbb0330ac2ebf1d59c467d5aa97b156c833 libpvrNULL_WSEGL.so
6d7991b79dd10fe3fcda561dd886ef66c698fe59ee62d6668191f1f020e7c621 libsrv_um.so
524bfb2ef820f846872a0d0d907c2aaba48151f5f264c786a5c6f53879fb8d22 libusc.so
S
tar -xJf "$HERE/dist/brick/gpu119.tar.xz" -C "$T"
# the build with gpu-km-power.patch: one without it looks the same and keeps the
# GPU's power on for good
[ "$(sha256sum < "$T/usr/lib/chaos-gpu/pvrsrvkm.ko" | cut -d' ' -f1)" = 879c9687947eb065dc44501753b6bc33db934d3bc4ebcff900c0549447640b7d ] ||
	no "pvrsrvkm.ko isn't the build it should be"
for m in pvrsrvkm dc_sunxi; do
	[ -n "$M" ] && [ "$(magic "$T/usr/lib/chaos-gpu/$m.ko")" = "$M" ] || no "$m.ko is for another kernel"
	install -m 644 "$T/usr/lib/chaos-gpu/$m.ko" "$R/usr/lib/brick/$m.ko"
done
strings "$R/usr/lib/brick/pvrsrvkm.ko" | grep -q 'rogueddk 1.19@6345021' || no "the module isn't 1.19"
install -m 644 "$R/usr/lib/brick/pvrsrvkm.ko" "$N/pvrsrvkm.ko"      # one module, wherever it is looked for
for f in rgx.fw.22.102.54.38 rgx.sh.22.102.54.38; do install -m 644 "$N/firmware/$f" "$R/lib/firmware/$f"; done
echo "DDK 1.19@6345021" > "$N/all"
echo "gpu119-all: the whole system on DDK 1.19"
