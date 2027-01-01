#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
#
# ChaOS: the GPU's driver for Dreamcast games (src/dreamcast.h). Since
# 2.9.6-test the whole system runs DDK 1.19 (tools/gpu119-all.sh) and this
# changes nothing but its mark. Without usr/lib/chaos-gpu/all, as in 2.9.5-test:
# Deadcast draws with Vulkan, which TortOS's PowerVR driver (DDK 1.11) hasn't
# got; 1.19 has, and needs its own kernel module and firmware, so 1.19 is there
# only between these two:
#
#   gpu.sh new     1.11 out, 1.19 in. On any failure 1.11 back in, and 1.
#   gpu.sh old     1.19 out, 1.11 in. 1 if that can't be done: only a restart
#                  brings the screen's driver back then.
#   gpu.sh recover old, after a launcher that died in between: whatever still
#                  has the GPU open is ended first.
#
# Nothing may have the GPU open: the launcher is a new process by then, with no
# video of its own, and its resident emulator has ended. Each step is said, for
# the log. /tmp/chaos-gpu-new is there from the first step out to the last one
# back, for a launcher that died in between.
#
# The two firmwares have the same name, so the kernel is told the folder. It
# reads it when a driver first wants its firmware: 1.11 finding 1.19's there
# would be no picture at all, so putting it back is checked.
# CHAOS_GPU_* are a check's stand-ins (make check-dreamcast).
NEW=${CHAOS_GPU_NEW:-/usr/lib/chaos-gpu}
OLD=${CHAOS_GPU_OLD:-/usr/lib/brick}
FW=${CHAOS_GPU_FW:-/sys/module/firmware_class/parameters/path}
MODS=${CHAOS_GPU_MODS:-/proc/modules}
DRI=${CHAOS_GPU_DRI:-/dev/dri}
MARK=${CHAOS_GPU_MARK:-/tmp/chaos-gpu-new}
PROC=${CHAOS_GPU_PROC:-/proc}

say() { echo "gpu: $*"; }
loaded() { grep -q "^$1 " "$MODS"; }

out() {
	loaded "$1" || return 0
	i=0
	# 3 s: the driver lets go of a program that has just ended in its own time
	until err=$(rmmod "$1" 2>&1); do
		i=$((i + 1))
		[ $i -lt 30 ] || { say "$1 won't unload: $err"; return 1; }
		sleep 0.1
	done
	say "$1 out"
}

in_() {
	loaded "$(basename "$1" .ko)" && return 0
	err=$(insmod "$1" 2>&1) || { say "$1 won't load: $err"; return 1; }
	say "$1 in"
}

firmware() {
	if [ -n "$1" ]; then printf '%s' "$1" > "$FW"; else printf '\0' > "$FW"; fi
	[ "$(tr -d '\0\n' < "$FW")" = "$1" ] || { say "the firmware's folder couldn't be set"; return 1; }
}

node() {
	i=0
	until ls "$DRI"/renderD* > /dev/null 2>&1 || [ $i -ge 30 ]; do i=$((i + 1)); sleep 0.1; done
	ls "$DRI"/renderD* > /dev/null 2>&1 || { say "no $DRI/renderD* after 3 s"; return 1; }
}

old() {
	# whichever pvrsrvkm is in, it goes: the two have one name
	if [ -e "$MARK.in" ]; then out dc_sunxi && out pvrsrvkm || return 1; rm -f "$MARK.in"; fi
	firmware "" || return 1
	in_ "$OLD/pvrsrvkm.ko" && in_ "$OLD/dc_sunxi.ko" || return 1
	rm -f "$MARK"
	say "the system's driver again"
}

new() {
	: > "$MARK"
	out dc_sunxi && out pvrsrvkm || return 1
	firmware "$NEW/firmware" || return 1
	: > "$MARK.in"
	in_ "$NEW/pvrsrvkm.ko" && node || return 1
	say "the driver with Vulkan"
}

# TERM, 3 s to save and end, then KILL
holders() {
	# one ls for them all: a program for each descriptor took most of a minute
	ls -l "$PROC"/[0-9]*/fd 2> /dev/null |
		awk '/\/fd:$/ { n = split($0, a, "/"); p = a[n - 1] } / -> \/dev\/dri\// && p != "" { print p; p = "" }'
}
free_gpu() {
	i=0
	while h=$(holders); [ -n "$h" ]; do
		case $i in
		0) say "still using the GPU, ended:" $h; kill -TERM $h 2> /dev/null
		   kill -CONT $h 2> /dev/null ;;   # one stopped, under the power menu, hears it
		30) kill -KILL $h 2> /dev/null ;;
		40) say "and won't end:" $h; return 0 ;;
		esac
		i=$((i + 1)); sleep 0.1
	done
}

# A system on 1.19 altogether (tools/gpu119-all.sh): no driver to change or put
# back. The mark all the same, for a launcher that died with the game running:
# the next one ends what still has the GPU open, and puts the screen right.
if [ -e "$NEW/all" ]; then
	case "$1" in
	new) ls "$DRI"/renderD* > /dev/null 2>&1 || { say "no $DRI/renderD*"; exit 1; }
	     : > "$MARK"; say "the system's driver has Vulkan" ;;
	recover) [ ! -e "$MARK" ] || free_gpu; rm -f "$MARK" ;;
	old) rm -f "$MARK" ;;
	*) echo "usage: $0 new|old|recover" >&2; exit 2 ;;
	esac
	exit 0
fi

case "$1" in
recover)
	[ -e "$MARK" ] || exit 0
	free_gpu
	old && exit 0
	# one that opened it just after the look
	free_gpu
	old
	;;
new)
	for f in "$NEW/pvrsrvkm.ko" "$NEW/libvulkan.so.1" "$NEW/firmware/rgx.fw.22.102.54.38" "$OLD/pvrsrvkm.ko" "$OLD/dc_sunxi.ko"; do
		[ -s "$f" ] || { say "no $f"; exit 1; }
	done
	new && exit 0
	old || say "and the system's driver didn't come back"
	exit 1
	;;
old)
	[ -e "$MARK" ] || exit 0
	old
	;;
*) echo "usage: $0 new|old|recover" >&2; exit 2 ;;
esac
