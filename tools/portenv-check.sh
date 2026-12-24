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
# 32-bit ports, by the system there is and not by what the probe kept: a card
# updated from a ChaOS without them, and one put back on it
ld=/bin/sh
try "updated, PortMaster's note from before" "" "1gb aarch64 analog_0" "0/0/1gb aarch64 analog_0 armhf"
try "updated, a new note" "$pro" "aarch64 analog_0 armhf power" "2/2/aarch64 power analog_0 analog_1 analog_2 armhf"
ld=
try "back on one without" "" "aarch64 analog_0 armhf" "0/0/aarch64 analog_0"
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
