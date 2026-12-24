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
	got=$(CHAOS_STICKS="$2" DEVICE_CAPABILITIES="$3" HOME=/nonexistent controlfolder=/nonexistent \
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
[ $fails = 0 ] || exit 1
echo "portenv: ok"
