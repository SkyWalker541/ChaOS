#!/bin/sh
# ChaOS: make check-portenv. What a port and PortMaster's app are told the
# device has: res/ports/mod_ChaOS.txt, sourced as they source it.
#
# What broke: it said no sticks on every device, so a port on a Brick Pro that
# asks (ANALOG_STICKS; about fifty do) set itself up for none, and
# PortMaster's app, by DEVICE_CAPABILITIES, left out those that want sticks
# (2.9.2-test and before, 2026-12-23).
#
#   tools/portenv-check.sh
ROOT=$(cd "$(dirname "$0")/.." && pwd)
fails=0
# CHAOS_STICKS, the capabilities PortMaster's probe found, what must come out
try() {
	got=$(CHAOS_ARMHF_LD="${ld:-/nonexistent}" CHAOS_STICKS="$2" DEVICE_CAPABILITIES="$3" HOME=/nonexistent controlfolder=/nonexistent \
		bash -c '. "$0"; get_controls 2> /dev/null; echo "$ANALOG_STICKS/$ANALOGSTICKS/$DEVICE_CAPABILITIES"' \
		"$ROOT/res/ports/mod_ChaOS.txt")
	[ "$got" = "$4" ] && return
	echo "portenv: $1: got \"$got\", not \"$4\""
	fails=1
}
pro="leftx:a0~,lefty:a1~,rightx:a2~,righty:a3~,"
try "a Brick" "" "1gb 4:3 aarch64 analog_0 power" "0/0/1gb 4:3 aarch64 power analog_0"
try "a Brick Pro, its pad not believed by the probe" "$pro" "aarch64 analog_0 power" \
	"2/2/aarch64 power analog_0 analog_1 analog_2"
try "a Brick Pro, believed" "$pro" "aarch64 analog_0 analog_1 analog_2" "2/2/aarch64 analog_0 analog_1 analog_2"
try "a Pro's card in a Brick" "" "aarch64 analog_0 analog_1 analog_2" "0/0/aarch64 analog_0"
try "no probe has run" "$pro" "" "2/2/"
# what it says it is: a Brick, a Brick Pro, and another device's name let be
is() {
	got=$(CHAOS_VERSION="$2" CFW_VERSION=2026.02.3 DEVICE_NAME="$3" DEVICE_CPU="$4" HOME=/nonexistent controlfolder=/nonexistent \
		bash -c '. "$0"; echo "$CFW_VERSION/$DEVICE_NAME/$DEVICE_CPU"' "$ROOT/res/ports/mod_ChaOS.txt")
	[ "$got" = "$5" ] || { echo "portenv: $1: got \"$got\", not \"$5\""; fails=1; }
}
is "a Brick" 2.9.3 sun50iw10 a133plus "2.9.3/TrimUI Brick/a133plus"
is "a Brick Pro" 2.9.3 "TrimUI Brick Pro" a133 "2.9.3/TrimUI Brick Pro/a133plus"
is "no version to say" "" "TrimUI Brick Pro" a133plus "2026.02.3/TrimUI Brick Pro/a133plus"
# 32-bit ports, by the system there is and not by what the probe kept: a card
# updated from a ChaOS without them, and one put back on it
ld=/bin/sh
try "updated, PortMaster's note from before" "" "1gb aarch64 analog_0" "0/0/1gb aarch64 analog_0 armhf"
try "updated, a new note" "$pro" "aarch64 analog_0 armhf power" "2/2/aarch64 power analog_0 analog_1 analog_2 armhf"
ld=
try "back on one without" "" "aarch64 analog_0 armhf" "0/0/aarch64 analog_0"
# PortMaster's notes put right too, by run.sh's own lines: once, and only that
T=$(mktemp -d) && trap 'rm -rf "$T"' EXIT
note='DEVICE_NAME="TrimUI Brick Pro"
DEVICE_HAS_ARMHF="N"
DEVICE_CAPABILITIES="1gb aarch64 analog_0"'
echo "$note" > "$T/device_info_chaos_a b.env"; echo "$note" > "$T/device_info_muos_x.env"
sed -n '/^# PortMaster.s notes of the device/,/^fi$/p' "$ROOT/res/ports/run.sh" > "$T/lines"
[ -s "$T/lines" ] || { echo "portenv: run.sh's lines for the notes aren't there"; fails=1; }
for i in 1 2; do PM="$T" CHAOS_ARMHF_LD=/bin/sh sh "$T/lines"; done
[ "$(cat "$T/device_info_chaos_a b.env")" = 'DEVICE_NAME="TrimUI Brick Pro"
DEVICE_HAS_ARMHF="Y"
DEVICE_CAPABILITIES="1gb aarch64 analog_0 armhf"' ] || { echo "portenv: a note isn't put right: $(cat "$T/device_info_chaos_a b.env")"; fails=1; }
[ "$(cat "$T/device_info_muos_x.env")" = "$note" ] || { echo "portenv: another system's note was changed"; fails=1; }
echo "$note" > "$T/device_info_chaos_a b.env"; PM="$T" CHAOS_ARMHF_LD=/nonexistent sh "$T/lines"
[ "$(cat "$T/device_info_chaos_a b.env")" = "$note" ] || { echo "portenv: changed where there are no 32-bit ports"; fails=1; }
# Minecraft Java's one setting, by run.sh's own lines: no file, one with it on,
# one without it, one already right; every other line as it was; another port not
sed -n '/^# Minecraft Java Edition/,/^unset _mc$/p' "$ROOT/res/ports/run.sh" > "$T/mc"
[ -s "$T/mc" ] || { echo "portenv: run.sh's lines for Minecraft aren't there"; fails=1; }
echo 'GAMEDIR=/$directory/ports/minecraftjava' > "$T/Minecraft.sh"; echo 'GAMEDIR=/x/ports/other' > "$T/Other.sh"
mc() { PORT="$T/$1" CHAOS_MC_DIR="$T/mcj" sh "$T/mc" > /dev/null; cat "$T/mcj/.minecraft/options.txt" 2> /dev/null; }
same() { [ "$2" = "$3" ] || { echo "portenv: Minecraft, $1: got \"$2\""; fails=1; }; }
[ -z "$(mc Minecraft.sh)" ] || { echo "portenv: Minecraft's folder made where it isn't installed"; fails=1; }
mkdir -p "$T/mcj"
same "another port" "$(mc Other.sh)" ""
same "no file" "$(mc Minecraft.sh)" "version:1343
fboEnable:false"
printf 'version:1343\nfov:0.5\nfboEnable:true\nlang:de_de\n' > "$T/mcj/.minecraft/options.txt"
same "on" "$(mc Minecraft.sh)" "version:1343
fov:0.5
fboEnable:false
lang:de_de"
same "already off" "$(mc Minecraft.sh)" "version:1343
fov:0.5
fboEnable:false
lang:de_de"
printf 'fov:0.5' > "$T/mcj/.minecraft/options.txt"
same "without the line" "$(mc Minecraft.sh)" "fov:0.5
fboEnable:false"
# The pad hidden with Fix Double Buttons on, by run.sh's own lines, and
# never from gptokeyb (2026-12-26: the game opened it beside gptokeyb's keys,
# and every button did two things)
sed -n '/^# A game that takes gptokeyb.s keys and opens/,/^fi$/p' "$ROOT/res/ports/run.sh" > "$T/keys"
[ -s "$T/keys" ] || { echo "portenv: run.sh's lines for the pad aren't there"; fails=1; }
printf '#!/bin/sh\necho "$1 ${SDL_GAMECONTROLLER_IGNORE_DEVICES:-sees it}"\n' > "$T/gptokeyb"; chmod +x "$T/gptokeyb"
pad() {
	(export CHAOS_KEYS_ONLY="$1"; . "$T/keys" > /dev/null
	GPTOKEYB=" $T/gptokeyb " GPTOKEYB2="$2" HOME=/nonexistent controlfolder=/nonexistent \
		bash -c '. "$0"; $GPTOKEYB one; $GPTOKEYB2 two; echo "game ${SDL_GAMECONTROLLER_IGNORE_DEVICES:-sees it}"' \
		"$ROOT/res/ports/mod_ChaOS.txt" 2> /dev/null | tr '\n' ',')
}
same2() { [ "$2" = "$3" ] || { echo "portenv: the pad, $1: got \"$2\""; fails=1; }; }
same2 "Fix Double Buttons on" "$(pad 1 " env A=1 $T/gptokeyb ")" "one sees it,two sees it,game 0x0000/0x0000,"
same2 "without gptokeyb2" "$(pad 1 "")" "one sees it,game 0x0000/0x0000,"
same2 "off" "$(pad "" " $T/gptokeyb ")" "one sees it,two sees it,game sees it,"
# the log's line for a game that reads the pad beside gptokeyb's keys: this
# port's own processes alone, by group, and only with gptokeyb at it too
sed -n '/^chaos_pad_twice() {/,/^}/p' "$ROOT/res/ports/run.sh" > "$T/twice"
[ -s "$T/twice" ] || { echo "portenv: run.sh's look at who has the pad isn't there"; fails=1; }
mkdir -p "$T/p/bus/input"
printf 'I: Bus=0019\nN: Name="axp2202-pek"\nH: Handlers=kbd event0 \n\nI: Bus=0019\nN: Name="Brick Gamepad"\nP: Phys=\nH: Handlers=kbd js0 event3 \n\nI: Bus=0003\nN: Name="Fake Keyboard"\nH: Handlers=sysrq kbd event31 \n' > "$T/p/bus/input/devices"
proc() { # pid group name device
	mkdir -p "$T/p/$1/fd"; echo "$3" > "$T/p/$1/comm"; echo "$1 ($3) S 1 $2 $2 0" > "$T/p/$1/stat"
	ln -sf /dev/null "$T/p/$1/fd/0"; [ -z "$4" ] || { ln -sf "/dev/input/$4" "$T/p/$1/fd/5"; ln -sf "/dev/input/$4" "$T/p/$1/fd/6"; }
}
twice() {
	for sh in "bash" "busybox sh"; do
		command -v ${sh%% *} > /dev/null || continue
		got=$(CHAOS_PROC="$T/p" $sh -c '. "$1"; chaos_pad_twice 50' x "$T/twice" 2>&1 | sed 's/.*itself (\(.*\)) as well.*/\1/')
		[ "$got" = "$2" ] || { echo "portenv: the pad read twice, $1 ($sh): got \"$got\", not \"$2\""; fails=1; }
	done
}
proc 9 9 tortos.elf event3; proc 50 50 run.sh ""; proc 60 50 gptokeyb.aarch64 event3; proc 61 50 "my game (x)" event31
twice "a game on the keys alone" ""
proc 61 50 "my game (x)" js0
twice "a game with the pad open as well" "my game (x)"
[ "$(CHAOS_PROC="$T/p" CHAOS_KEYS_ONLY=1 bash -c '. "$1"; chaos_pad_twice 50' x "$T/twice" | grep -c 'turn on')" = 0 ] ||
	{ echo "portenv: told to turn on what is on"; fails=1; }
proc 62 50 other event3
twice "two of them" "my game (x), other"
proc 60 9 gptokeyb.aarch64 event3
twice "no mapper of this port's" ""
# and what PortMaster's own app makes of that, when its code is here
if [ -f "${PM_PYLIBS:-/nonexistent}/harbourmaster/hm_ports.py" ]; then
	caps=$(CHAOS_ARMHF_LD=/bin/sh DEVICE_CAPABILITIES="1gb aarch64 analog_0" HOME=/nonexistent controlfolder=/nonexistent \
		bash -c '. "$0"; echo "$DEVICE_CAPABILITIES"' "$ROOT/res/ports/mod_ChaOS.txt")
	PYTHONPATH="$PM_PYLIBS:$PM_PYLIBS/../exlibs" python3 - "$caps" <<'EOF' || fails=1
import sys
from harbourmaster.util import match_requirements
caps = sys.argv[1].split()
ok = match_requirements(caps, ['armhf']) and match_requirements(caps, ['armhf|aarch64']) and not match_requirements(caps, ['analog_2'])
print('portenv: PortMaster itself: a 32-bit port', 'fits' if ok else 'is REFUSED')
sys.exit(not ok)
EOF
fi
[ $fails = 0 ] || exit 1
echo "portenv: ok"
