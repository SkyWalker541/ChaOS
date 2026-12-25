#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# ChaOS: whether the GPU driver for Dreamcast games (dist/brick/gpu119.tar.xz)
# is whole, one version, and for the kernel of the root it is put in.
#
#   tools/gpu119-check.sh ROOT
R=$1 N=$1/usr/lib/chaos-gpu bad=0
no() { echo "gpu119: $*" >&2; bad=1; }
V='1.19@6345021'
magic() { strings "$1" | sed -n 's/^vermagic=//p' | head -1; }
# TrimUI's files, byte for byte (knulli-cfw/ge8300-drivers 3213ecb has them)
while read -r sum f; do
	[ "$(sha256sum < "$N/$f" 2>/dev/null | cut -d' ' -f1)" = "$sum" ] || no "$f isn't the file it should be"
done <<'S'
87822f8ada445a0d3b1577182ef17182802f2debd235a1eb7aec269e585f06f5 libVK_IMG.so.1
6d7991b79dd10fe3fcda561dd886ef66c698fe59ee62d6668191f1f020e7c621 libsrv_um.so
d49ba981e0a824e16650cedf030a38c8b140e99212bbe4129d7656f1844b2cfb libufwriter.so
524bfb2ef820f846872a0d0d907c2aaba48151f5f264c786a5c6f53879fb8d22 libusc.so
d52a6a22e9cd44b40930ddaf3669f3be93935b8741a8c3ae76a90149dc7e09b9 libvulkan.so.1
262026355671bc0f2005bd6cf7fa02d4bfa5fe0d3100f185357081cd07fab91c firmware/rgx.fw.22.102.54.38
d1604a4a462ec21ac96cfc7849f98c211db7c95146fdf0cfc26579b519398680 firmware/rgx.sh.22.102.54.38
S
[ "$(readlink "$N/libVK_IMG.so")" = libVK_IMG.so.1 ] || no "no libVK_IMG.so, the name libvulkan opens"
strings "$N/pvrsrvkm.ko" 2>/dev/null | grep -q "rogueddk $V" || no "the module isn't $V"
[ -n "$(magic "$N/pvrsrvkm.ko")" ] && [ "$(magic "$N/pvrsrvkm.ko")" = "$(magic "$R/usr/lib/brick/pvrsrvkm.ko")" ] ||
	no "the module is for another kernel: $(magic "$N/pvrsrvkm.ko")"
# Runtime power off once for its one on: a second time, in pvr_drm_unload, left
# the count short and no Dreamcast game after a start's first could begin (the
# maintainer's Brick Pro, 2026-12-25). Two calls: at its end, and after an error
for o in ${OBJDUMP:-aarch64-linux-gnu-objdump llvm-objdump objdump}; do
	t=$("$o" -r "$N/pvrsrvkm.ko" 2>/dev/null | grep -E '__pm_runtime_(disable|resume)') || continue
	n=$(echo "$t" | grep -c __pm_runtime_disable)
	[ "$n" = 2 ] || no "the module turns the GPU's runtime power off in $n places, not 2"
	n=
	break
done
[ -z "${n-x}" ] || [ "$bad" = 1 ] || echo "gpu119: no objdump here reads the module; its runtime power not checked" >&2
exit $bad
