#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# ChaOS: power, or an empty battery, in a Dreamcast game turns the Brick off.
# What broke (2.9.5-test to 2.9.6-test, Public 2.9.4): the game leaves word for
# the launcher after it, "off", and marks itself to be gone back into at the
# next start. That launcher took the mark first: back into the game, with its
# menu up, and the word thrown away. Needs `make native`.
ROOT=$(cd "$(dirname "$0")/.." && pwd); cd "$ROOT" || exit 1
A=/tmp/chaos-dreamcast-after; Q=/tmp/chaos-dreamcast; P=/tmp/tortos_poweroff
S=$(mktemp -d); trap 'rm -rf "$S"; rm -f $A $Q $P' EXIT
bad=0
ck() { if [ "$1" = "$2" ]; then echo "ok   $3"; else echo "FAIL $3"; bad=1; fi; }
mkdir -p "$S/root" "$S/roms/Dreamcast" "$S/card/Bios" "$S/card/Saves/States/Dreamcast" "$S/ud"
cp config/systems.cfg "$S/root/"; : > "$S/roms/Dreamcast/Hollow Keep.chd"; echo x > "$S/card/Bios/dc_boot.bin"
go() {
	printf 'DC\nHollow Keep.chd\n' > "$S/root/.playing"
	rm -f $A $Q $P; [ -z "$1" ] || echo "$1" > $A
	TORTOS_ROOT=$S/root TORTOS_ROMS=$S/roms TORTOS_CARD=$S/card TORTOS_USERDATA=$S/ud TORTOS_SHARED=$S/root \
		TORTOS_FONT=res/fonts/menu.ttf SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy timeout -s KILL 12 ./build-native/tortos > "$S/log" 2>&1
}
echo x > "$S/card/Saves/States/Dreamcast/Hollow Keep.chd.auto.state"
go off
grep -q 'power: turning off' "$S/log"; ck $? 0 "a game ended by power: the Brick turns off"
[ -f $P ]; ck $? 0 "and launch.sh is told"
[ ! -f $Q ]; ck $? 0 "the game isn't started again first"
grep -q 'Hollow Keep' "$S/root/.playing" 2> /dev/null; ck $? 0 "it is gone back into at the next start"
if [ -x /usr/lib/chaos-deadcast/deadcast ] && [ -r /usr/lib/chaos-gpu/pvrsrvkm.ko ]; then
	go ""
	grep -q 'the launcher makes way' "$S/log"; ck $? 0 "with no word to turn off, the game is gone back into"
	[ ! -f $P ]; ck $? 0 "and the Brick stays on"
else
	echo "note no Deadcast here: going back in not tried"
	# and here gpu.sh can't be run, as when the driver can't be changed
	printf 'DC\nHollow Keep.chd\n' > "$S/root/.playing"; rm -f $A $P
	printf 'Hollow Keep.chd\nHollow Keep\nmenu\n' > $Q
	TORTOS_ROOT=$S/root TORTOS_ROMS=$S/roms TORTOS_CARD=$S/card TORTOS_USERDATA=$S/ud TORTOS_SHARED=$S/root \
		TORTOS_FONT=res/fonts/menu.ttf SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy timeout -s KILL 12 ./build-native/tortos --dreamcast > "$S/log" 2>&1
	[ ! -f $Q ]; ck $? 0 "a game that can't be started was tried"
	[ ! -f "$S/root/.playing" ]; ck $? 0 "and isn't tried again at the next start"
fi
exit $bad
