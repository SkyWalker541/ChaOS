#!/bin/sh
# ChaOS: make check-portfollow. A port's sound follows the Bluetooth headset
# (tools/alsafollow/chaos-follow.c), on the Brick's own ALSA and the libraries
# ports use, under qemu-user, as check-portaudio runs them.
#
# Until 2.8.14-test a port kept the output it started with: on a headset that
# dropped it played into nothing, silent until quit (the maintainer's Gone
# Fishing, 2026-12-11: "the stream started over", then OpenAL's "No such
# device"); started on the speaker, it stayed there when a headset came.
#
# Each way a port plays (ALSA linked, OpenAL Soft, SDL), with ChaOS's ALSA
# helper preloaded as run.sh does, to stand-in devices
# (tools/alsafollow/testsink.c) that play in real time and count what they
# get: the headset drops while the port plays and comes back; a port started
# on the speaker gets the headset when it comes; with follow off (Audio Output
# Speaker, a cable) it doesn't; a headset gone before the port starts.
#
#   tools/portfollow-check.sh BUILD_DIR
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
B=$1
[ -n "$B" ] || { echo "usage: tools/portfollow-check.sh BUILD_DIR" >&2; exit 2; }
F=$ROOT/tools/fixtures/brick-alsa
LIBC=/usr/aarch64-linux-gnu
S=${SYSROOT:-/tmp/claude-0/sysroot}
fail() { echo "portfollow-check: $*" >&2; exit 1; }

for t in aarch64-linux-gnu-gcc qemu-aarch64; do
	command -v $t > /dev/null 2>&1 ||
		fail "needs $t (apt install gcc-aarch64-linux-gnu qemu-user): no check is skipped"
done
# ALSA's headers for the plugins: the Brick's sysroot's, else this machine's
# (the plugin API is the same: ioplug 1.0.2)
INC=$S/usr/include
[ -f "$INC/alsa/pcm_ioplug.h" ] || INC=/usr/include
[ -f "$INC/alsa/pcm_ioplug.h" ] || fail "needs ALSA's headers (libasound2-dev, or SYSROOT=the Brick's)"

rm -rf "$B"
mkdir -p "$B/lib" "$B/st" "$B/home"
B=$(cd "$B" && pwd)       # ALSA takes a relative lib path as under its own folder
cc_a64() { aarch64-linux-gnu-gcc -std=gnu11 -O2 -Wall -Wextra -Werror "$@"; }
cc_a64 -o "$B/portaudio-check" "$ROOT/tools/portaudio-check.c" -ldl
cc_a64 -o "$B/portaudio-check-linked" "$ROOT/tools/portaudio-check.c" -ldl -Wl,--no-as-needed "$F/lib/libasound.so.2"
cc_a64 -shared -fPIC -o "$B/alsafix.so" "$ROOT/tools/alsafix/chaos-alsafix.c" -ldl
for p in chaos-follow:chaosfollow testsink:chaostestsink; do
	cc_a64 -DPIC -shared -fPIC -isystem "$INC" -o "$B/libasound_module_pcm_${p#*:}.so" \
		"$ROOT/tools/alsafollow/${p%:*}.c" "$F/lib/libasound.so.2"
done
# and the one that ships, if it is there, is this source's
[ -f "$ROOT/dist/brick/libasound_module_pcm_chaosfollow.so" ] && cp "$ROOT/dist/brick/libasound_module_pcm_chaosfollow.so" "$B/shipped.so"
tar xJf "$ROOT/dist/brick/portlibs.tar.xz" -C "$B" usr/lib/libopenal.so.1 usr/lib/libopenal.so.1.24.3 \
	usr/lib/chaos-ports/libSDL2-2.0.so.0 usr/lib/chaos-ports/libSDL2-2.0.so.0.3200.10
cp "$F/lib/libasound.so.2" "$B/lib/"
# the Brick's alsa.conf, its hooks loading nothing of this machine's
sed -e "s#\"/var/lib/alsa/conf.d\"#\"$B/none\"#" -e "s#\"/usr/etc/alsa/conf.d\"#\"$B/none\"#" \
    -e "s#\"/etc/alsa/conf.d\"#\"$B/none\"#" -e "s#\"/etc/asound.conf|||/usr/etc/asound.conf\"#\"$B/none\"#" \
    "$F/share/alsa.conf" > "$B/alsa.conf"
printf '[general]\nfrequency = 44100\n' > "$B/alsoft.conf"

# the configuration res/ports/sound.sh writes, with stand-ins for the
# headset and the mixer
conf() {     # PLUGIN HEADSET FOLLOW GONE_AT ANNOUNCE_AT [HEADSET_RATE [FORMAT_LINE [SPEAKER]]] -> $B/follow.conf
	cat > "$B/follow.conf" <<EOF
pcm_type.chaosfollow { lib "$1" }
pcm_type.chaostestsink { lib "$B/libasound_module_pcm_chaostestsink.so" }
pcm.bt_TEST { type chaostestsink id "hs" dir "$B/st" gone_at $4 only_rate ${6:-0} linkdir "$B/sys/hci0:2" }
pcm.mixer { type chaostestsink id "spk" dir "$B/st" dmix 1 announce_at $5 announce "$B/sink" revive "$B/st/hs.gone" line "bt_TEST" linkdir "$B/sys/hci0:2" ${7:+format \"$7\"} }
pcm.chaos_speaker { type plug slave.pcm "${8:-mixer}" }
pcm.chaos_headset {
	@args [ PCM FORMAT CHANNELS RATE ]
	@args.PCM { type string }
	@args.FORMAT { type string }
	@args.CHANNELS { type integer }
	@args.RATE { type integer }
	type plug
	slave { pcm \$PCM format \$FORMAT channels \$CHANNELS rate \$RATE }
}
pcm.chaos_follow { type chaosfollow headset "$2" headset_rate ${6:-48000} speaker "chaos_speaker" via "chaos_headset" sinkfile "$B/sink" btsys "$B/sys" follow $3 rate 48000 channels 2 ${QUIET:+quiet_ms $QUIET} }
pcm.!default { type plug slave { pcm "chaos_follow" format S16_LE channels 2 rate 48000 } }
EOF
}
frames() { cat "$B/st/$1.frames" 2> /dev/null || echo 0; }

play() {     # WAY -> its output; the stand-ins' counts in $B/st
	rm -f "$B/st/"* "$B/sink"
	rm -rf "$B/sys"; mkdir -p "$B/sys"
	prog=$B/portaudio-check
	[ "$1" = alsa ] && prog=$B/portaudio-check-linked
	qemu-aarch64 -L "$LIBC" -E HOME="$B/home" -E XDG_CONFIG_HOME="$B/home" \
		-E LD_PRELOAD="$B/alsafix.so" -E LD_LIBRARY_PATH="$B/lib:$B/usr/lib:$B/usr/lib/chaos-ports" \
		-E ALSA_CONFIG_DIR="$F/share" -E ALSA_CONFIG_PATH="$B/alsa.conf:$B/follow.conf" \
		-E ALSOFT_CONF="$B/alsoft.conf" -E ALSOFT_LOGLEVEL=0 -E SDL_AUDIODRIVER=alsa \
		-E PA_PLAY_MS=5000 "$prog" "$1" 2>&1
}

PLUGIN=$B/libasound_module_pcm_chaosfollow.so
for way in alsa openal sdl; do
	# on the headset, which drops after a second and is back a second later
	conf "$PLUGIN" bt_TEST 1 48000 48000
	out=$(play $way) || fail "$way: the port's sound stopped when the headset dropped: $(echo "$out" | tail -3)"
	echo "$out" | grep -q "the headset went: the sound goes to the speaker" ||
		fail "$way: the headset dropped and the sound didn't move: $(echo "$out" | tail -3)"
	echo "$out" | grep -q "a headset connected: the sound goes to it" ||
		fail "$way: the headset came back and the sound didn't: $(echo "$out" | tail -3)"
	[ "$(frames spk)" -gt 0 ] && [ "$(frames hs)" -gt 0 ] ||
		fail "$way: speaker $(frames spk) frames, headset (since it came back) $(frames hs)"
	echo "ok: $way: the headset drops, the speaker plays, the headset back, it plays there again"

	# started on the speaker, a headset comes and the sound goes to it
	conf "$PLUGIN" "" 1 -1 24000
	out=$(play $way) || fail "$way: from the speaker: $(echo "$out" | tail -3)"
	[ "$(frames hs)" -gt 0 ] && echo "$out" | grep -q "a headset connected" ||
		fail "$way: a headset connected while on the speaker, and the sound stayed: $(echo "$out" | tail -3)"
	# with follow off (Audio Output: Speaker, or a cable), it stays
	conf "$PLUGIN" "" 0 -1 24000
	out=$(play $way) || fail "$way: follow off: $(echo "$out" | tail -3)"
	[ "$(frames hs)" = 0 ] && [ "$(frames spk)" -gt 0 ] ||
		fail "$way: with follow off a headset took the sound: headset $(frames hs) frames"
	echo "ok: $way: on the speaker, a headset that comes takes the sound, unless Audio Output says not"
done

# The headset back with the sink file just as it was: the same name and the
# same link number (128 every time on the maintainer's Pro), the reconnect
# loop not having looked in between. It was never tried again (2026-12-11):
# now its link's kernel folder, gone and back, says so
conf "$PLUGIN" bt_TEST 1 48000 48000
rm -f "$B/st/"*; rm -rf "$B/sys"; mkdir -p "$B/sys/hci0:2"; printf 'bt_TEST\n2\n' > "$B/sink"
out=$(qemu-aarch64 -L "$LIBC" -E HOME="$B/home" -E LD_PRELOAD="$B/alsafix.so" -E LD_LIBRARY_PATH="$B/lib" \
	-E ALSA_CONFIG_DIR="$F/share" -E ALSA_CONFIG_PATH="$B/alsa.conf:$B/follow.conf" -E PA_PLAY_MS=5000 \
	"$B/portaudio-check-linked" alsa 2>&1) || fail "the headset back as it was: $(echo "$out" | tail -3)"
echo "$out" | grep -q "the headset went" && echo "$out" | grep -q "a headset connected" && [ "$(frames hs)" -gt 0 ] ||
	fail "the headset back with the sink file as it was, and the sound stayed: $(echo "$out" | grep chaos-follow | head -4)"
echo "ok: the headset back with the same name and link: its link's folder says so, and the sound goes back"

# its link back a second before its stream (tried then, and it fails), then
# the loop writing the same words anew once the stream is up: tried again
# then, not ten seconds later
conf "$PLUGIN" bt_TEST 1 48000 96000
sed -i 's|announce_at 96000|relink_at 48000 announce_at 96000|' "$B/follow.conf"
rm -f "$B/st/"*; rm -rf "$B/sys"; mkdir -p "$B/sys/hci0:2"; printf 'bt_TEST\n2\n' > "$B/sink"
out=$(qemu-aarch64 -L "$LIBC" -E HOME="$B/home" -E LD_PRELOAD="$B/alsafix.so" -E LD_LIBRARY_PATH="$B/lib" \
	-E ALSA_CONFIG_DIR="$F/share" -E ALSA_CONFIG_PATH="$B/alsa.conf:$B/follow.conf" -E PA_PLAY_MS=6000 \
	"$B/portaudio-check-linked" alsa 2>&1) || fail "its link before its stream: $(echo "$out" | tail -3)"
echo "$out" | grep -q "a headset connected" && [ "$(frames hs)" -gt 0 ] ||
	fail "its link back before its stream, then written anew: the sound stayed: $(echo "$out" | grep chaos-follow | head -4)"
echo "ok: its link back before its stream, the file written anew once it is: the sound goes back then"

# SDL with PICO-8's and Celeste Classic's 4096 samples: it opens, under the
# plugin's buffer (at most the mixer's 4096 frames), and plays
conf "$PLUGIN" "" 1 -1 -1
rm -f "$B/st/"* "$B/sink"
out=$(qemu-aarch64 -L "$LIBC" -E HOME="$B/home" -E LD_PRELOAD="$B/alsafix.so" \
	-E LD_LIBRARY_PATH="$B/lib:$B/usr/lib:$B/usr/lib/chaos-ports" -E ALSA_CONFIG_DIR="$F/share" \
	-E ALSA_CONFIG_PATH="$B/alsa.conf:$B/follow.conf" -E SDL_AUDIODRIVER=alsa -E PA_SDL_SAMPLES=4096 \
	-E PA_PLAY_MS=2000 "$B/portaudio-check" sdl 2>&1) && [ "$(frames spk)" -gt 0 ] ||
	fail "SDL with 4096 samples: $(echo "$out" | tail -3)"
echo "ok: SDL with PICO-8's 4096 samples plays through it"

# 44.1 kHz in small periods, as SDL_mixer ports open it, against the mixer as
# it starts: only at its start threshold, the whole buffer. The plugin's
# pointer held the port one period short, so the mixer never filled, never
# started, and the port was silent: SDL at 44100 Hz with 512 samples, plain
# ALSA at 44100 in periods of 256 or 512 (the second review, 2026-12-11)
for v in "sdl PA_SDL_SAMPLES=512" "sdl PA_SDL_SAMPLES=1024" "alsa PA_ALSA_US=23000" "alsa PA_ALSA_US=11600"; do
	conf "$PLUGIN" "" 1 -1 -1
	rm -f "$B/st/"* "$B/sink"; rm -rf "$B/sys"; mkdir -p "$B/sys"
	prog=$B/portaudio-check; [ "${v%% *}" = alsa ] && prog=$B/portaudio-check-linked
	t0=$(date +%s)
	out=$(timeout 30 qemu-aarch64 -L "$LIBC" -E HOME="$B/home" -E LD_PRELOAD="$B/alsafix.so" \
		-E LD_LIBRARY_PATH="$B/lib:$B/usr/lib:$B/usr/lib/chaos-ports" -E ALSA_CONFIG_DIR="$F/share" \
		-E ALSA_CONFIG_PATH="$B/alsa.conf:$B/follow.conf" -E SDL_AUDIODRIVER=alsa -E "${v#* }" \
		-E PA_PLAY_MS=2000 "$prog" "${v%% *}" 2>&1) && [ "$(frames spk)" -gt 0 ] ||
		fail "44.1 kHz, $v, to the mixer as it starts: silent ($(frames spk) frames): $(echo "$out" | tail -2)"
	[ $(($(date +%s) - t0)) -le 15 ] || fail "44.1 kHz, $v: it took $(($(date +%s) - t0)) s for 2 s of sound"
done
echo "ok: at 44.1 kHz in small periods, as SDL_mixer ports play, the mixer starts and plays"

# the headset gone and staying gone while the sink file still names it, as
# it does until the reconnect loop's next look: to the speaker once, and not
# tried again every second (open, fail, fall back), only when the file is
# written anew or after ten seconds
conf "$PLUGIN" bt_TEST 1 24000 -1
rm -f "$B/st/"*; rm -rf "$B/sys"; mkdir -p "$B/sys"; printf 'bt_TEST\n1\n' > "$B/sink"
out=$(qemu-aarch64 -L "$LIBC" -E HOME="$B/home" -E LD_PRELOAD="$B/alsafix.so" -E LD_LIBRARY_PATH="$B/lib" \
	-E ALSA_CONFIG_DIR="$F/share" -E ALSA_CONFIG_PATH="$B/alsa.conf:$B/follow.conf" -E PA_PLAY_MS=5000 \
	"$B/portaudio-check-linked" alsa 2>&1) || fail "a headset that stays gone: $(echo "$out" | tail -3)"
[ "$(echo "$out" | grep -c 'the headset went')" = 1 ] && ! echo "$out" | grep -q 'a headset connected' &&
	[ "$(frames spk)" -gt 0 ] || fail "a headset that stays gone, still named: $(echo "$out" | grep chaos-follow | head -5)"
echo "ok: a headset gone and still named: the speaker, once, no retry each second"

# a headset at 44.1 kHz that connects while the port plays on the speaker:
# opened at its own rate, from the sink file's third line (bluealsa takes
# another as a codec change, which dropped the headset: 2.8.1-test2, the
# review); with no third line, 48 kHz, which this one refuses, so the
# speaker plays on, as nothing is forced on it
conf "$PLUGIN" "" 1 -1 24000 44100 "S16_LE 2 44100"
out=$(play alsa) || fail "a 44.1 kHz headset: $(echo "$out" | tail -3)"
echo "$out" | grep -q "a headset connected" && [ "$(frames hs)" -gt 0 ] ||
	fail "a 44.1 kHz headset that connected wasn't opened at its rate: $(echo "$out" | grep chaos-follow | head -3)"
conf "$PLUGIN" "" 1 -1 24000 44100
out=$(play alsa) || fail "a 44.1 kHz headset, no format: $(echo "$out" | tail -3)"
[ "$(frames hs)" = 0 ] && [ "$(frames spk)" -gt 0 ] || fail "a headset forced to 48 kHz: $(frames hs) frames"
# and one that was there at the start, at 44.1 kHz (sound.sh's headset_rate)
conf "$PLUGIN" bt_TEST 1 -1 -1 44100
out=$(play alsa) && [ "$(frames hs)" -gt 0 ] || fail "a 44.1 kHz headset at the start: $(echo "$out" | grep chaos-follow | head -3)"
echo "ok: a headset is opened at its own rate, at the start and when it connects"

# no speaker that opens: the port neither spins nor floods its log (the
# review: 20 s of sound taken in 0.07 s, 2001 lines of ALSA's)
conf "$PLUGIN" "" 0 -1 -1 "" "" nomixer
rm -f "$B/st/"*
t0=$(date +%s)
out=$(play alsa 2>&1) || fail "no speaker: the port's sound stopped: $(echo "$out" | tail -3)"
t1=$(date +%s)
[ $((t1 - t0)) -ge 4 ] || fail "no speaker: 5 s of sound taken in $((t1 - t0)) s: the port spins"
[ "$(echo "$out" | wc -l)" -lt 30 ] || fail "no speaker: $(echo "$out" | wc -l) lines in the log"
echo "ok: with no speaker to open, the port plays in time into nothing, and says little"

# a headset gone before the port opens it: the speaker, from the start
conf "$PLUGIN" bt_TEST 1 -1 -1
rm -f "$B/st/"*; : > "$B/st/hs.gone"
out=$(PA_PLAY_MS=1000 qemu-aarch64 -L "$LIBC" -E HOME="$B/home" -E LD_PRELOAD="$B/alsafix.so" \
	-E LD_LIBRARY_PATH="$B/lib" -E ALSA_CONFIG_DIR="$F/share" -E ALSA_CONFIG_PATH="$B/alsa.conf:$B/follow.conf" \
	-E PA_PLAY_MS=1000 "$B/portaudio-check-linked" alsa 2>&1) || fail "a headset gone at the start: $(echo "$out" | tail -3)"
[ "$(frames spk)" -gt 0 ] && echo "$out" | grep -q "the headset didn't open: the sound goes to the speaker" ||
	fail "a headset gone at the start, and the speaker didn't play: $(echo "$out" | tail -3)"
echo "ok: a headset gone before the port starts: the speaker plays"

# Quiet, the Brick Pro's (2026-12-16): its amp turned the board's noise into
# a squelch while a port held the speaker open with only silence in it
# (PortMaster's menus, a port loading). With quiet_ms the speaker is let go
# after that much silence, the port paced by the clock, and opened again at
# its first sound: 2 s of silence and then 1 s of a tone, let go at 0.3 s
for q in 300 ""; do
	QUIET=$q conf "$PLUGIN" "" 0 -1 -1
	rm -f "$B/st/"* "$B/sink"; rm -rf "$B/sys"; mkdir -p "$B/sys"
	t0=$(date +%s)
	out=$(qemu-aarch64 -L "$LIBC" -E HOME="$B/home" -E LD_PRELOAD="$B/alsafix.so" -E LD_LIBRARY_PATH="$B/lib" \
		-E ALSA_CONFIG_DIR="$F/share" -E ALSA_CONFIG_PATH="$B/alsa.conf:$B/follow.conf" -E PA_PLAY_MS=3000 \
		-E PA_ALSA_TONE_AT=2000 "$B/portaudio-check-linked" alsa 2>&1) || fail "quiet ${q:-off}: $(echo "$out" | tail -3)"
	took=$(($(date +%s) - t0))
	[ "$took" -ge 2 ] || fail "quiet ${q:-off}: 3 s of sound taken in $took s: the port spins"
	n=$(frames spk)
	if [ -n "$q" ]; then
		# not opened at the start (the Pro's speaker path stayed powered
		# for seconds after a close: a squelch over every launch), opened
		# at the tone: the 1 s of tone reached it, none of the 2 s before
		echo "$out" | grep -q "quiet: the speaker opens at the first sound" && echo "$out" | grep -q "sound again: the speaker opened" ||
			fail "quiet: the speaker wasn't held back and opened at the sound: $(echo "$out" | grep chaos-follow | head -4)"
		[ "$n" -gt 40000 ] && [ "$n" -lt 60000 ] || fail "quiet: the speaker got $n frames of 144000"
	else
		! echo "$out" | grep -q "quiet:" && [ "$n" -gt 110000 ] ||
			fail "no quiet_ms (a Brick): the speaker was let go, or got $n frames"
	fi
done
echo "ok: on the Pro the speaker is let go while a port is quiet, and opened at its sound; a Brick as before"

# Through what res/ports/sound.sh writes, as run.sh calls it: the Brick's
# alsa.conf, the launcher's .asoundrc naming the headset, /etc/asound.conf's
# mixer (stand-ins both), the plugin as built
printf 'pcm_type.chaostestsink { lib "%s" }\npcm.mixer { type chaostestsink id "spk" dir "%s" dmix 1 announce_at 48000 announce "%s" revive "%s" line "bt_TEST" linkdir "%s" }\n' \
	"$B/libasound_module_pcm_chaostestsink.so" "$B/st" "$B/sink" "$B/st/hs.gone" "$B/sys/hci0:2" > "$B/asound.conf"
printf 'pcm.bt_TEST { type chaostestsink id "hs" dir "%s" gone_at 48000 linkdir "%s" }\n' "$B/st" "$B/sys/hci0:2" > "$B/asoundrc"
sed -e "s#\"/var/lib/alsa/conf.d\"#\"$B/none\"#" -e "s#\"/usr/etc/alsa/conf.d\"#\"$B/none\"#" \
    -e "s#\"/etc/alsa/conf.d\"#\"$B/none\"#" "$F/share/alsa.conf" > "$B/alsa-brick.conf"
rm -f "$B/st/"* "$B/sink"
rm -rf "$B/sys"; mkdir -p "$B/sys"
out=$(CHAOS_PORT_FOLLOW=1 CHAOS_ASOUND_CONF="$B/asound.conf" CHAOS_BTSINK="$B/sink" CHAOS_BTSYS="$B/sys" sh -c \
	'. "$0" && chaos_port_sound "$1" "$2" "$3" "$4" "$5" && echo "PATH=$ALSA_CONFIG_PATH"' \
	"$ROOT/res/ports/sound.sh" bt_TEST "$B/asoundrc" "$B/alsa-brick.conf" "$B" "$PLUGIN") || fail "sound.sh: $out"
echo "$out" | grep -q "sound through the Bluetooth headset, to the mixer if it drops" || fail "sound.sh said: $out"
path=$(echo "$out" | sed -n 's/^PATH=//p')
# its /etc/asound.conf, the stand-in's (qemu-user can't redirect alsa.conf's access() to it)
sed -i "s#\"/etc/asound.conf|||/usr/etc/asound.conf\"#\"$B/asound.conf\"#" "$B/chaos-ports-alsa.conf"
out=$(qemu-aarch64 -L "$LIBC" -E HOME="$B/home" -E LD_PRELOAD="$B/alsafix.so" -E LD_LIBRARY_PATH="$B/lib" \
	-E ALSA_CONFIG_DIR="$F/share" -E ALSA_CONFIG_PATH="$path" -E PA_PLAY_MS=5000 \
	"$B/portaudio-check-linked" alsa 2>&1) || fail "through sound.sh's configuration: $(echo "$out" | tail -3)"
echo "$out" | grep -q "the headset went" && echo "$out" | grep -q "a headset connected" && [ "$(frames hs)" -gt 0 ] &&
	[ "$(frames spk)" -gt 0 ] || fail "through sound.sh's configuration, the sound didn't follow: $(echo "$out" | tail -3)"
echo "ok: through the configuration sound.sh writes, too"

# sound.sh, Audio Output Speaker: on a Brick and, since the Pro's kernel gates
# its amp (2026-12-17), on a Pro too, the mixer, nothing in between; the
# quiet gate only when CHAOS_PORT_QUIET_MS asks for it (pro-quiet)
printf 'TrimUI Brick Pro\000' > "$B/model.pro"; printf 'TrimUI Brick\000' > "$B/model.brick"
cp "$B/model.pro" "$B/model.pro-quiet"
for m in pro-quiet pro brick; do
	rm -f "$B/chaos-ports-follow.conf"
	q=; [ $m = pro-quiet ] && q=2000
	out=$(CHAOS_PORT_QUIET_MS=$q CHAOS_PORT_FOLLOW=0 CHAOS_DT_MODEL="$B/model.$m" CHAOS_ASOUND_CONF="$B/asound.conf" sh -c \
		'. "$0" && chaos_port_sound "" "$1" "$2" "$3" "$4" && echo "PATH=$ALSA_CONFIG_PATH"' \
		"$ROOT/res/ports/sound.sh" "$B/asoundrc" "$B/alsa-brick.conf" "$B" "$PLUGIN") || fail "sound.sh, $m: $out"
	if [ $m = pro-quiet ]; then
		grep -q '^    quiet_ms 2000$' "$B/chaos-ports-follow.conf" && echo "$out" | grep -q "let go while the port is quiet" ||
			fail "sound.sh on a Pro with CHAOS_PORT_QUIET_MS: no quiet: $out"
	else
		[ ! -f "$B/chaos-ports-follow.conf" ] && ! echo "$out" | grep -q "quiet" &&
			echo "$out" | grep -q "sound through the shared mixer" || fail "sound.sh on a $m changed: $out"
	fi
done
echo "ok: sound.sh leaves the Pro's speaker to its kernel; quiet only when asked"

# nothing in the port's log names the headset (its name holds its address)
grep -q 'fprintf.*headset\[\|fprintf.*name' "$ROOT/tools/alsafollow/chaos-follow.c" &&
	fail "chaos-follow.c prints a headset's name"
# and the one that ships plays as this source's does: the first case again
[ -f "$B/shipped.so" ] || fail "no dist/brick/libasound_module_pcm_chaosfollow.so (tools/build-alsafollow.sh)"
conf "$B/shipped.so" bt_TEST 1 48000 48000
out=$(play alsa) && echo "$out" | grep -q "the headset went" && echo "$out" | grep -q "a headset connected" &&
	[ "$(frames hs)" -gt 0 ] || fail "the plugin that ships doesn't follow the headset: $(echo "$out" | tail -3)"
echo "ok: and the one that ships (dist/brick) does the same"
echo "ok: a port's sound follows the headset, in each way a port plays"
