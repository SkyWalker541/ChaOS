#!/bin/sh
# ChaOS: make check-btloop. Bluetooth's reconnect loop, TortOS's own in
# launch.sh (bt_loop, bt_reconnect, bt_park; TortOS ead491b, which ChaOS
# takes in place of its own loop script from 2026-11-27), run here with
# stand-ins for the tools:
#
# - with Bluetooth off it sleeps on /tmp/tortos_bton and dials nothing;
# - the menu turning Bluetooth on opens that pipe (bt_loop_wake, src/bt.c),
#   and the loop dials a remembered headset and publishes it, where the
#   sound goes (/tmp/tortos_btsink). Without this a headset connected after
#   turning Bluetooth on said Connected and played on the speaker until a
#   restart (2026-11-27);
# - turned off, it withdraws the headset and sleeps again, without spinning;
# - it dials during games too, as TortOS has it (an exception to gaming
#   first: CLAUDE.md), so no game guard comes back.
#
# Only the paths are changed, so the loop runs off this machine's /sys and
# /tmp: launch.sh's functions are otherwise run as the card has them.
#
#   tools/btloop-check.sh BUILD_DIR
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
B=$1
[ -n "$B" ] || { echo "usage: tools/btloop-check.sh BUILD_DIR" >&2; exit 2; }
fail() { [ -n "$LOOP" ] && kill "$LOOP" 2> /dev/null; echo "btloop-check: $*" >&2; exit 1; }
L=$ROOT/sd/brick/launch.sh
rm -rf "$B"
mkdir -p "$B/bin"

for f in bt_a2dp_ready bt_reconnect bt_park bt_loop; do
	[ "$(grep -c "^$f() {\$" "$L")" = 1 ] || fail "launch.sh has changed: no one $f()"
done
grep -q 'chaos-playing' "$L" && fail "a game guard is in the loop: TortOS's loop dials during games"
grep -q '^if \[ "$BLUETOOTH" != 1 \]; then bt_loop & fi$' "$L" ||
	fail "launch.sh no longer starts the loop with Bluetooth off at boot: nothing would wake"

A=00:11:22:33:44:55
H=A8:F5:E1:4A:93:71
mkdir -p "$B/bonds/$A/$H"
printf 'Trusted=true\n\n[LinkKey]\nKey=0\n' > "$B/bonds/$A/$H/info"
# the tools: an adapter, a headset that connects when dialed, its stream
printf '#!/bin/sh\necho "	BD Address: %s  ACL MTU: 1021:8"\n' "$A" > "$B/bin/hciconfig"
printf '#!/bin/sh\necho "Connections:"\n[ -f "%s/up" ] && echo "	> ACL %s handle 7 state 1 lm MASTER"\nexit 0\n' "$B" "$H" > "$B/bin/hcitool"
cat > "$B/bin/bluetoothctl" <<EOF
#!/bin/sh
echo "\$*" >> "$B/btctl.log"
case "\$1" in
connect) touch "$B/up" ;;
info) if [ -f "$B/up" ]; then echo "	Connected: yes"; else echo "	Connected: no"; fi ;;
esac
exit 0
EOF
printf '#!/bin/sh\necho "hci0: %s [Headset], trusted audio-headset"\necho "  A2DP (SBC): PCM playback 2 channels 44100 Hz"\n' "$H" > "$B/bin/bluealsa-aplay"
chmod 755 "$B/bin/"*

# The functions as launch.sh has them, their paths moved under $B
{
	echo 'bt_pcm_name() { echo "bt_$(echo "$1" | tr : _)"; }'
	echo 'bt_on() { echo "bt_on called" >> "'"$B"'/btctl.log"; }'
	for f in bt_a2dp_ready bt_reconnect bt_park bt_loop; do
		sed -n "/^$f() {\$/,/^}\$/p" "$L"
	done
	echo 'BLUETOOTH=0'
	echo 'bt_loop'
} | sed "s|/sys/class/bluetooth/hci0|$B/hci0|g; s|/var/lib/bluetooth/|$B/bonds/|g; s|/tmp/tortos_|$B/tortos_|g" > "$B/loop.sh"
grep -q '/sys/\|/var/lib/\|/tmp/' "$B/loop.sh" && fail "a path of the card's is left in the copy: check the seds"
sh -n "$B/loop.sh" || fail "the loop doesn't parse"

calls() { [ -f "$B/btctl.log" ] && wc -l < "$B/btctl.log" || echo 0; }
# wait up to $1 tenths of a second for the test in the rest
until_() { t=$1; shift; while [ "$t" -gt 0 ]; do "$@" && return 0; sleep 0.1; t=$((t - 1)); done; return 1; }

PATH="$B/bin:$PATH" sh "$B/loop.sh" > /dev/null 2>&1 &
LOOP=$!

# Off: asleep on the pipe, nothing dialed, and still there a while later
until_ 30 test -p "$B/tortos_bton" || fail "with Bluetooth off the loop made no pipe to wait on"
sleep 1
kill -0 "$LOOP" 2> /dev/null || fail "with Bluetooth off the loop ended: nothing would be woken"
[ "$(calls)" = 0 ] || fail "with Bluetooth off the loop dialed: $(cat "$B/btctl.log")"
grep -q 'bt_on called' "$B/btctl.log" 2> /dev/null && fail "bt_on ran with Bluetooth off"
echo "ok: with Bluetooth off it sleeps on the pipe and dials nothing"

# On from the menu: the adapter is there, then the pipe is opened as
# bt_loop_wake opens it (no write; the open is the message)
touch "$B/hci0"
timeout 3 sh -c ': > "$1"' sh "$B/tortos_bton" || fail "nothing was waiting on the pipe"
until_ 100 grep -qs "^connect $H\$" "$B/btctl.log" || fail "woken, it didn't dial the remembered headset"
until_ 30 test -f "$B/tortos_btsink" || fail "it connected the headset and published nowhere for the sound to go"
[ "$(head -n 1 "$B/tortos_btsink")" = "bt_$(echo "$H" | tr : _)" ] || fail "it published the wrong headset: $(cat "$B/tortos_btsink")"
echo "ok: woken from the menu, it dials the remembered headset and the sound follows it"

# Off from the menu: the adapter goes; the headset is withdrawn, and the loop
# sleeps on the pipe again rather than spinning
rm -f "$B/hci0"
until_ 30 sh -c '! test -f "$1"' sh "$B/tortos_btsink" || fail "turned off, the headset was left as where the sound goes"
sleep 1
n=$(calls)
sleep 2
[ "$(calls)" = "$n" ] || fail "turned off, the loop kept asking bluetoothctl"
kill -0 "$LOOP" 2> /dev/null || fail "turned off, the loop ended: turning on again would wake nothing"
echo "ok: turned off, it withdraws the headset and sleeps again"

# Woken with no adapter (a switch that failed): it sleeps again, no spin
rm -f "$B/up"
timeout 3 sh -c ': > "$1"' sh "$B/tortos_bton" || fail "nothing was waiting on the pipe the second time"
sleep 4
n=$(calls)
sleep 1
[ "$(calls)" = "$n" ] || fail "woken with no adapter, the loop spun"
kill -0 "$LOOP" 2> /dev/null || fail "woken with no adapter, the loop ended"
echo "ok: woken with no adapter, it sleeps again"

kill "$LOOP" 2> /dev/null || true
# its children: sleep, read on the pipe
pkill -f "$B/loop.sh" 2> /dev/null || true
wait "$LOOP" 2> /dev/null || true
