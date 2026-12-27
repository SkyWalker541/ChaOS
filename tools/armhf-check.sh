#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# ChaOS: make check-armhf. What 32-bit ports stand on (tools/build-armhf.sh):
#
# - the set itself: whole, and all of one kind (tools/armhf-check.py);
# - gl32: a program that draws in every way a port may (tools/gl32/gltest.c)
#   prints the same on this machine's driver itself and through the bridge;
# - snd32: a tone comes out whole, on time and no later than the port asked,
#   and a port that stops for a moment is told it ran dry and goes on.
#
# Both halves are built for this machine: the code is the same, and what is
# particular to 32-bit programs (the set) is what the first part looks at.
#
#   tools/armhf-check.sh BUILD_DIR
ROOT=$(cd "$(dirname "$0")/.." && pwd)
B=${1:?usage: $0 BUILD_DIR}
T=$ROOT/tools
fail() { echo "armhf: $*" >&2; exit 1; }
rm -rf "$B"
mkdir -p "$B/gen" "$B/st"
B=$(cd "$B" && pwd)
python3 "$T/armhf-check.py" "$ROOT/dist/brick/armhf.tar.xz" "$ROOT/dist/brick/portset/PACKAGES32.txt" \
	"$T/fixtures/ports-ask-for-32.txt" || exit 1

set -e
CCW="cc -std=gnu11 -O2 -Wall -Wextra -Werror"
python3 "$T/gl32/gen.py" "$B/gen"
$CCW -DGL32_TEST -I"$B/gen" -I"$T/gl32" -o "$B/gl32" "$T/gl32/server.c" -ldl -lpthread
$CCW -fPIC -shared -fvisibility=hidden -I"$B/gen" -I"$T/gl32" -o "$B/libchaos-gl32.so" "$T/gl32/client.c" -lpthread
$CCW -o "$B/gltest" "$T/gl32/gltest.c" -ldl -lpthread
$CCW -I"$T/snd32" -o "$B/snd32" "$T/snd32/player.c" -lasound
$CCW -fPIC -shared -I"$T/snd32" -o "$B/libchaos32.so" "$T/snd32/plugin.c" -lasound
$CCW -DPIC -fPIC -shared -o "$B/libtestsink.so" "$T/alsafollow/testsink.c" -lasound
$CCW -o "$B/tone" "$T/snd32/tone.c" -lasound -lm
set +e

export EGL_LOG_LEVEL=fatal LIBGL_ALWAYS_SOFTWARE=1
"$B/gltest" libEGL.so.1 libGLESv2.so.2 direct > "$B/direct.txt" 2> "$B/direct.err" ||
	fail "this machine's own OpenGL ES doesn't draw (apt install libegl1 libgles2 libgl1-mesa-dri): $(tail -1 "$B/direct.txt")"
CHAOS_GL32_SERVER=$B/gl32 timeout 120 "$B/gltest" "$B/libchaos-gl32.so" "$B/libchaos-gl32.so" bridge > "$B/bridge.txt" 2> "$B/bridge.err" ||
	fail "through the bridge it stopped: $(tail -3 "$B/bridge.err")"
diff "$B/direct.txt" "$B/bridge.txt" || fail "drawn through the bridge, it isn't the same (< the driver itself, > the bridge)"
[ "$(wc -l < "$B/direct.txt")" -gt 45 ] || fail "the test didn't run to its end"
# Closing a port asks its whole group to end, the helper too: one that went
# at once took the port with it, before it could save (the review, 2026-12-24)
out=$(CHAOS_GL32_SERVER=$B/gl32 setsid timeout --foreground 30 "$B/gltest" "$B/libchaos-gl32.so" "$B/libchaos-gl32.so" close 2>&1)
echo "$out" | grep -q '^closed after five more frames, error 0$' || fail "a port asked to close can't draw while it saves: $(echo "$out" | tail -1)"
echo "armhf: ok: OpenGL ES 2 is the same through the bridge ($(wc -l < "$B/direct.txt") results)"

# the port's ALSA has the one device, the player's this machine's stand-in
printf 'pcm_type.chaos32 { lib "%s" }\npcm.!default { type plug slave.pcm { type chaos32 } }\n' "$B/libchaos32.so" > "$B/port.conf"
printf 'pcm_type.chaostestsink { lib "%s" }\npcm.mixer { type chaostestsink id "spk" dir "%s" dmix 1 }\npcm.!default { type plug slave.pcm "mixer" }\n' \
	"$B/libtestsink.so" "$B/st" > "$B/player.conf"
printf '#!/bin/sh\nALSA_CONFIG_PATH="%s" exec "%s"\n' "$B/player.conf" "$B/snd32" > "$B/player"
chmod +x "$B/player"
# RATE CHANNELS GAP: played, and checked. In real time, so a machine busy
# with something else for a moment makes it run dry too (GitHub's did, on a
# commit that changed only notes): GOES of them, the later ones further apart,
# and one has to be right. One that is wrong is wrong every time. Three in six
# seconds all fell in the other checks' busiest minute, three release builds
# in a row (2026-12-25).
GOES='1 2 3 4 5 6 7 8 9 10 11 12'
breather() { [ "$1" -lt 3 ] || sleep 5; }
tone() {
	for go in $GOES; do
		why=$(tone_once "$@") && return
		echo "armhf: go $go: $why" >&2
		breather "$go"
	done
	fail "${why#armhf: }"
}
tone_once() (
	fail() { echo "armhf: $*"; exit 1; }
	rm -f "$B/st/"*
	out=$(ALSA_CONFIG_PATH="$B/port.conf" CHAOS_SND32_PLAYER="$B/player" ${3:+env GAP=1} timeout 30 "$B/tone" "$1" "$2" 2 2> "$B/tone.err")
	set -- "$1" "$2" "${3:-0}" $out
	[ $# = 7 ] || fail "sound at $1 Hz, $2 channels: $out $(tail -2 "$B/tone.err")"
	got=$(cat "$B/st/spk.frames" 2> /dev/null)
	# all of it, at the mixer's 48 kHz (a rate converter keeps a little)
	want=$(($4 * 48000 / $1))
	[ "${got:-0}" -ge $((want - 400)) ] && [ "$got" -le $((want + 400)) ] || fail "sound at $1 Hz: $got frames came out of $want"
	[ "$5" -ge $((19 + $3 * 2)) ] && [ "$5" -le $((24 + $3 * 5)) ] || fail "sound at $1 Hz: 2 s of it took $5 tenths"
	[ "$6" = "$3" ] || fail "sound at $1 Hz: ran dry $6 times, not $3"
	[ "$7" -le 65 ] || fail "sound at $1 Hz: $7 ms late, for a buffer of 60"
)
tone 48000 2
tone 44100 2
tone 22050 1
tone 48000 2 1
# small buffers, written to in pieces that aren't periods: ran dry fifty
# times in 3 s until the port was told of room as it came (the same review)
for s in "512 1024 300" "512 1024 100" "1024 2048 700"; do
	for go in $GOES; do      # as above
		rm -f "$B/st/"*
		out=$(ALSA_CONFIG_PATH="$B/port.conf" CHAOS_SND32_PLAYER="$B/player" timeout 30 "$B/tone" 48000 2 2 - $s 2> "$B/tone.err")
		set -- $out
		[ $# = 4 ] && [ "$3" = 0 ] && break
		breather "$go"
	done
	[ $# = 4 ] && [ "$3" = 0 ] || fail "a period, buffer and write of $s: ran dry (frames, tenths, times dry, ms: $out)"
done
# and the samples themselves, each in its place and its channel
rm -f "$B/st/"*
SINK_KEEP=1 ALSA_CONFIG_PATH="$B/port.conf" CHAOS_SND32_PLAYER="$B/player" timeout 30 "$B/tone" 48000 2 2 > /dev/null 2>&1
python3 - "$B/st/spk.raw" <<'PY' || fail "the samples that came out aren't the ones that went in"
import array, math, sys
a = array.array('h', open(sys.argv[1], 'rb').read())
n = len(a) // 2
bad = [i for i in range(n) for k in (0, 1)
       if abs(a[i * 2 + k] - (.25 if k else .5) * 32768 * math.sin(i * 6.2831853 * 440 / 48000)) > 40]
sys.exit(0 if n >= 96000 and not bad else print('%d frames, first wrong at %s' % (n, bad[:1])) or 1)
PY
# its helper ends with it
sleep 1
for p in /proc/[0-9]*/exe; do
	case "$(readlink "$p" 2> /dev/null)" in "$B"/*) fail "a helper is still running after its port" ;; esac
done
echo "armhf: ok: sound comes out whole and on time, and goes on after running dry"
