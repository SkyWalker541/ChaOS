#!/bin/sh
# ChaOS: make check-btloop. Bluetooth's reconnect loop as the card has it,
# ChaOS/bt-reconnect.sh, written from launch.sh as tools/chaos-image.sh does
# (tools/chaos-btloop.sh says what broke): that it is cut out whole, that
# bt_on's call can be swapped for it, that it runs, and that a second start
# leaves the first alone.
#
#   tools/btloop-check.sh BUILD_DIR
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
B=$1
[ -n "$B" ] || { echo "usage: tools/btloop-check.sh BUILD_DIR" >&2; exit 2; }
fail() { echo "btloop-check: $*" >&2; exit 1; }
rm -rf "$B"
mkdir -p "$B/bin" "$B/ChaOS"

# launch.sh as the image has it: ChaOS's folder (chaos-image.sh's first sed)
sed 's|/mnt/SDCARD/TortOS|/mnt/SDCARD/ChaOS|' "$ROOT/sd/brick/launch.sh" > "$B/launch.sh"
sh "$ROOT/tools/chaos-btloop.sh" "$B/launch.sh" "$B/bt-reconnect.sh"
grep -q '^TORTOS_DIR=/mnt/SDCARD/ChaOS$' "$B/bt-reconnect.sh" || fail "the script doesn't know ChaOS's folder"
grep -q 'tortos_btsink' "$B/bt-reconnect.sh" || fail "the loop's body didn't come with it"
[ "$(tail -n 1 "$B/bt-reconnect.sh")" = bt_reconnect ] || fail "the script doesn't run the loop"
[ "$(grep -c '^	bt_reconnect$' "$B/launch.sh")" = 1 ] || fail "bt_on no longer calls bt_reconnect once, as chaos-image.sh swaps"
echo "ok: the loop is launch.sh's own, cut out whole"

# It runs: with no adapter (hciconfig says nothing) the loop ends at once
printf '#!/bin/sh\nexit 0\n' > "$B/bin/hciconfig"
chmod 755 "$B/bin/hciconfig"
PATH="$B/bin:$PATH" CHAOS_BTLOOP_PID="$B/pid" timeout 10 sh "$B/bt-reconnect.sh" || fail "it didn't run"
[ -s "$B/pid" ] || fail "it left no pid for the launcher to stop it by"
echo "ok: it runs, and says its pid"

# A second start while one runs does nothing: a stand-in loop, by the name
# the launcher and the script look for
cp "$(command -v sleep)" "$B/bin/bt-reconnect"
"$B/bin/bt-reconnect" 30 &
held=$!
echo "$held" > "$B/pid"
PATH="$B/bin:$PATH" CHAOS_BTLOOP_PID="$B/pid" timeout 10 sh "$B/bt-reconnect.sh" || fail "the second start failed"
[ "$(cat "$B/pid")" = "$held" ] || { kill $held; fail "a second start replaced the running loop"; }
kill $held
wait $held 2> /dev/null || true
echo "ok: one loop at a time"

# Gaming first (ChaOS 2.8.1): during a game it dials no headset - a headset
# that's off costs five seconds of bluetoothctl and paging a pass, every
# twenty seconds of the game. Out of a game it dials as before. The real
# loop, with stand-ins for the tools and a bonded headset that's off.
A=00:11:22:33:44:55
H=A8:F5:E1:4A:93:71
mkdir -p "$B/bin2" "$B/bonds/$A/$H"
printf 'Trusted=true\n\n[LinkKey]\nKey=0\n' > "$B/bonds/$A/$H/info"
printf '#!/bin/sh\necho "	BD Address: %s  ACL MTU: 1021:8"\n' "$A" > "$B/bin2/hciconfig"
printf '#!/bin/sh\necho "Connections:"\n' > "$B/bin2/hcitool"
printf '#!/bin/sh\necho "$*" >> "%s/btctl.log"\n[ "$1" = info ] && echo "	Connected: no"\nexit 0\n' "$B" > "$B/bin2/bluetoothctl"
chmod 755 "$B/bin2/"*
dials() {     # [MARKER] -> how many times it dialed the headset in 3 s
	rm -f "$B/btctl.log" "$B/pid2"
	PATH="$B/bin2:$PATH" CHAOS_BTLOOP_PID="$B/pid2" CHAOS_BT_BONDS="$B/bonds" \
		CHAOS_PLAYING="${1:-$B/no-game}" timeout 3 sh "$B/bt-reconnect.sh" > /dev/null 2>&1 || true
	grep -c "^connect $H\$" "$B/btctl.log" 2> /dev/null || true
}
[ "$(dials)" -ge 1 ] || fail "out of a game it didn't dial the remembered headset: the check reads nothing"
: > "$B/playing"
[ "$(dials "$B/playing")" = 0 ] || fail "during a game it dialed a headset"
grep -q "^info $H\$" "$B/btctl.log" || fail "during a game it stopped looking at the links"
grep -q '"/tmp/chaos-playing"' "$ROOT/src/bt.h" || fail "the launcher's marker isn't the loop's"
echo "ok: no dialing during a game; the links still looked at"
