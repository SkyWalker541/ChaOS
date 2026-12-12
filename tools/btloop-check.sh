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
# - turned on again in the instant before it sleeps, it doesn't sleep: the
#   menu's wake found nobody on the pipe then, and 2.8.4-test's loop slept on
#   with Bluetooth on (ChaOS's bt_park, 2.8.5-test);
# - it dials during games too, as TortOS has it (an exception to gaming
#   first: CLAUDE.md), so no game guard comes back.
#
# Only the paths are changed, so the loop runs off this machine's /sys and
# /tmp: launch.sh's functions are otherwise run as the card has them.
#
#   tools/btloop-check.sh BUILD_DIR
# SH=busybox\ sh runs the loop in the card's shell (default: sh).
set -e
SH=${SH:-sh}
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
printf '#!/bin/sh\necho "hci0: %s [Headset], trusted audio-headset"\necho "  A2DP (SBC): S16_LE 2 channels 44100 Hz"\n' "$H" > "$B/bin/bluealsa-aplay"
chmod 755 "$B/bin/"*

# The functions as launch.sh has them, their paths moved under $B
{
	echo 'bt_pcm_name() { echo "bt_$(echo "$1" | tr : _)"; }'
	echo 'bt_on() { echo "bt_on called" >> "'"$B"'/btctl.log"; }'
	for f in bt_a2dp_ready bt_a2dp_format bt_reconnect bt_park bt_loop; do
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

PATH="$B/bin:$PATH" $SH "$B/loop.sh" > /dev/null 2>&1 &
LOOP=$!

# Off: asleep on the pipe, nothing dialed, and still there a while later
until_ 30 test -p "$B/tortos_bton" || fail "with Bluetooth off the loop made no pipe to wait on"
sleep 1
kill -0 "$LOOP" 2> /dev/null || fail "with Bluetooth off the loop ended: nothing would be woken"
[ "$(calls)" = 0 ] || fail "with Bluetooth off the loop dialed: $(cat "$B/btctl.log")"
grep -q 'bt_on called' "$B/btctl.log" 2> /dev/null && fail "bt_on ran with Bluetooth off"
echo "ok: with Bluetooth off it sleeps on the pipe and dials nothing"

# The open alone wakes nothing now: bt_park holds the pipe open itself
timeout 3 sh -c ': > "$1"' sh "$B/tortos_bton" || fail "the pipe wasn't held open"
sleep 1
[ "$(calls)" = 0 ] || fail "an open with no line woke the loop with Bluetooth off"

# On from the menu: the adapter is there, then a line in the pipe, as
# bt_loop_wake writes it
touch "$B/hci0"
timeout 3 sh -c 'printf "\n" > "$1"' sh "$B/tortos_bton" || fail "nothing was waiting on the pipe"
until_ 100 grep -qs "^connect $H\$" "$B/btctl.log" || fail "woken, it didn't dial the remembered headset"
until_ 30 test -f "$B/tortos_btsink" || fail "it connected the headset and published nowhere for the sound to go"
[ "$(head -n 1 "$B/tortos_btsink")" = "bt_$(echo "$H" | tr : _)" ] || fail "it published the wrong headset: $(cat "$B/tortos_btsink")"
# ChaOS 2.8.14-test: and its stream's format, for a port's sound that moves to
# it (the follow plugin opens it so: bluealsa takes another rate as a codec
# change, which dropped the headset)
[ "$(sed -n 3p "$B/tortos_btsink")" = "S16_LE 2 44100" ] || fail "the headset's format wasn't published: $(sed -n 3p "$B/tortos_btsink")"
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
timeout 3 sh -c 'printf "\n" > "$1"' sh "$B/tortos_bton" || fail "nothing was waiting on the pipe the second time"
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
LOOP=

# Turned on again in the instant before it sleeps: the menu's wake found
# nobody on the pipe (bt_loop_wake gave up, as it never waits), and the
# adapter is there. bt_park itself, as the loop calls it: it must not sleep.
# And with the adapter gone it sleeps until a line comes, however late.
{
	sed -n '/^bt_park() {$/,/^}$/p' "$B/loop.sh"
	echo 'bt_park; echo "parked: $?" > "'"$B"'/park.out"'
} > "$B/park.sh"
touch "$B/hci0"
rm -f "$B/park.out"
$SH "$B/park.sh" &
P=$!
until_ 20 test -s "$B/park.out" || { kill "$P" 2> /dev/null; fail "turned on before it slept, the loop slept on with Bluetooth on"; }
grep -qx 'parked: 0' "$B/park.out" || fail "bt_park said $(cat "$B/park.out")"
rm -f "$B/hci0" "$B/park.out"
$SH "$B/park.sh" &
P=$!
sleep 1
[ ! -e "$B/park.out" ] || fail "with Bluetooth off bt_park didn't sleep"
touch "$B/hci0"
sleep 0.5
[ ! -e "$B/park.out" ] || fail "asleep, bt_park woke on its own"
timeout 3 sh -c 'printf "\n" > "$1"' sh "$B/tortos_bton" || fail "bt_park wasn't on the pipe"
until_ 20 test -s "$B/park.out" || { kill "$P" 2> /dev/null; fail "a line didn't wake bt_park"; }
wait "$P" 2> /dev/null || true
echo "ok: turned on in the instant before it sleeps, it doesn't sleep; a later wake waits in the pipe"

# But only once a minute: bt_reconnect also returns with the adapter there
# when hciconfig gives no address, and a bt_park that never slept then made
# the loop a pass every 3 s, games included. Twice in a row with the adapter
# there: the second sleeps until a line.
{
	sed -n '/^bt_park() {$/,/^}$/p' "$B/loop.sh"
	echo 'bt_park; echo first > "'"$B"'/park.out"; bt_park; echo second >> "'"$B"'/park.out"'
} > "$B/park2.sh"
rm -f "$B/park.out"
$SH "$B/park2.sh" &
P=$!
until_ 20 grep -qs first "$B/park.out" || { kill "$P" 2> /dev/null; fail "the first bt_park slept with the adapter there"; }
sleep 1
grep -qs second "$B/park.out" && fail "bt_park didn't sleep the second time in a row: the loop would spin"
timeout 3 sh -c 'printf "\n" > "$1"' sh "$B/tortos_bton" || fail "the second bt_park wasn't on the pipe"
until_ 20 grep -qs second "$B/park.out" || { kill "$P" 2> /dev/null; fail "a line didn't wake the second bt_park"; }
wait "$P" 2> /dev/null || true
rm -f "$B/hci0"
echo "ok: and once a minute at most, so a loop with no address sleeps as TortOS's did"

pkill -f "$B/park.sh" 2> /dev/null || true

# Off from the menu in the middle of a pass, as the headset is published (the
# audit, 2026-12-10): bt_reconnect alone, its hcitool turning Bluetooth off
# when asked for the link's handle, just before the sink is written. The
# headset is withdrawn at once, not at the loop's next look (2 s or more).
mkdir -p "$B/mid/bin"
cp "$B/bin/"* "$B/mid/bin/"
printf '#!/bin/sh\necho "Connections:"\necho "	> ACL %s handle 7 state 1 lm MASTER"\n[ -f "%s/offmid" ] && rm -f "%s/hci0"\nexit 0\n' \
	"$H" "$B" "$B" > "$B/mid/bin/hcitool"
chmod 755 "$B/mid/bin/hcitool"
{
	echo 'bt_pcm_name() { echo "bt_$(echo "$1" | tr : _)"; }'
	for f in bt_a2dp_ready bt_a2dp_format bt_reconnect; do sed -n "/^$f() {\$/,/^}\$/p" "$L"; done
	echo 'bt_reconnect'
} | sed "s|/sys/class/bluetooth/hci0|$B/hci0|g; s|/var/lib/bluetooth/|$B/bonds/|g; s|/tmp/tortos_|$B/tortos_|g" > "$B/mid.sh"
rm -f "$B/tortos_btsink"
touch "$B/hci0" "$B/up" "$B/offmid"
PATH="$B/mid/bin:$PATH" $SH "$B/mid.sh" > /dev/null 2>&1 &
MID=$!
until_ 30 sh -c '! test -e "$1"' sh "$B/hci0" || { kill "$MID" 2> /dev/null; fail "the pass never asked for the link"; }
sleep 0.5
if test -f "$B/tortos_btsink"; then kill "$MID" 2> /dev/null; fail "off mid-pass, the headset was left published"; fi
kill "$MID" 2> /dev/null || true
rm -f "$B/offmid" "$B/up"
echo "ok: turned off as a pass publishes the headset, it is withdrawn at once"

# ChaOS 2.8.14-test: a headset that connected itself while Bluetooth was still
# starting at boot: its link up, no audio stream, ever, until it is dialed.
# The loop dialed only one not connected, so it waited, and Settings said
# Connected, until a tap there (the maintainer, 2026-12-11, AeroFit 2). Now
# a connected one whose stream doesn't come is dialed, and then published.
mkdir -p "$B/ns/bin"
cp "$B/bin/"* "$B/ns/bin/"
cat > "$B/ns/bin/bluetoothctl" <<EOF
#!/bin/sh
echo "\$*" >> "$B/ns.log"
case "\$1" in
connect) touch "$B/stream" ;;
info) echo "	Connected: yes" ;;
esac
exit 0
EOF
printf '#!/bin/sh\necho "hci0: %s [Headset], trusted audio-headset"\n[ -f "%s/stream" ] && echo "  A2DP (SBC): S16_LE 2 channels 44100 Hz"\nexit 0\n' \
	"$H" "$B" > "$B/ns/bin/bluealsa-aplay"
chmod 755 "$B/ns/bin/"*
{
	echo 'bt_pcm_name() { echo "bt_$(echo "$1" | tr : _)"; }'
	for f in bt_a2dp_ready bt_a2dp_format bt_reconnect; do sed -n "/^$f() {\$/,/^}\$/p" "$L"; done
	echo 'bt_reconnect'
} | sed "s|/sys/class/bluetooth/hci0|$B/hci0|g; s|/var/lib/bluetooth/|$B/bonds/|g; s|/tmp/tortos_|$B/tortos_|g" > "$B/ns.sh"
rm -f "$B/tortos_btsink" "$B/stream" "$B/ns.log"
touch "$B/hci0" "$B/up"
PATH="$B/ns/bin:$PATH" $SH "$B/ns.sh" > /dev/null 2>&1 &
NS=$!
until_ 200 test -f "$B/tortos_btsink" || { kill "$NS" 2> /dev/null; fail "a headset connected with no stream was never dialed: $(cat "$B/ns.log" 2> /dev/null | sort | uniq -c)"; }
kill "$NS" 2> /dev/null || true
pkill -f "$B/ns.sh" 2> /dev/null || true
grep -qx "connect $H" "$B/ns.log" || fail "published without a dial: $(cat "$B/ns.log")"
[ "$(grep -c "^connect " "$B/ns.log")" -le 2 ] || fail "dialed more than twice: $(grep -c "^connect " "$B/ns.log")"
rm -f "$B/up" "$B/stream"
echo "ok: a headset connected with no stream is dialed, as a tap in Settings does, and then published"
