#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# ChaOS: make check-portmount. res/ports/bin/mount, a port's runtime mounted:
# as it is on a kernel with loop devices, unpacked on one without or where
# the mount is refused, and an unpacked copy kept only while it is needed.
# The real mount is a stand-in that says what it was asked.
ROOT=$(cd "$(dirname "$0")/.." && pwd)
command -v mksquashfs > /dev/null && command -v unsquashfs > /dev/null || { echo "portmount: skipped (no squashfs-tools)"; exit 0; }
W=$(mktemp -d)
trap 'rm -rf "$W"' EXIT
fails=0
bad() { echo "portmount: $*"; fails=1; }
mkdir -p "$W/in" "$W/libs"
echo hi > "$W/in/godot"
mksquashfs "$W/in" "$W/libs/godot_4.3.squashfs" -quiet -no-progress > /dev/null 2>&1
printf '#!/bin/sh\necho "$*" >> "%s/said"\n[ -e "%s/refuse" ] && case "$*" in *loop*) exit 1 ;; esac\nexit 0\n' "$W" "$W" > "$W/real"
chmod +x "$W/real"
: > "$W/loops"
C=$W/libs/.chaos/godot_4.3
# LOOPS ARGS...: the mount, on a kernel with loop devices or without
m() { l=$1; shift; rm -f "$W/said"; CHAOS_REAL_MOUNT="$W/real" CHAOS_LOOP_CONTROL="$W/$l" sh "$ROOT/res/ports/bin/mount" "$@" 2> /dev/null; }
said() { cat "$W/said" 2> /dev/null; }
img=$W/libs/godot_4.3.squashfs

m loops "$img" "$W/a dir" || bad "a mount failed"
[ "$(said)" = "-t squashfs -o loop,ro $img $W/a dir" ] || bad "with loop devices: asked \"$(said)\""
[ -e "$C" ] && bad "with loop devices: unpacked as well"

m none "$img" "$W/dir" || bad "without loop devices: failed"
[ "$(said)" = "-o bind $C $W/dir" ] || bad "without loop devices: asked \"$(said)\""
[ "$(cat "$C/godot" 2> /dev/null)" = hi ] || bad "without loop devices: not unpacked"

m none --chaos-prepare "$img" && [ -e "$C/godot" ] || bad "preparing without loop devices: not kept"
m loops --chaos-prepare "$img" && [ ! -e "$C" ] || bad "preparing with loop devices: the unpacked copy still takes its room"

: > "$W/refuse"
m loops "$img" "$W/dir" || bad "refused: failed"
said | grep -q -- "-o bind $C $W/dir" || bad "refused: not unpacked and bound"
# every start would unpack it again
m loops --chaos-prepare "$img" && [ -e "$C/godot" ] || bad "refused: its unpacked copy taken off"

m loops -o bind /x /y; [ "$(said)" = "-o bind /x /y" ] || bad "another mount: asked \"$(said)\""
head -c 200 "$img" > "$W/libs/cut.squashfs"
m loops "$W/libs/cut.squashfs" "$W/dir" && bad "a damaged image: said to be mounted"
[ $fails = 0 ] || exit 1
echo "portmount: ok"
