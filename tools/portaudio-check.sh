#!/bin/sh
# ChaOS: make check-portaudio. Ports' sound, with the Brick's own ALSA and the
# libraries ports use, under qemu-user (tools/portaudio-check.c says why).
#
# 1. Each way a port plays - ALSA linked (Doukutsu-rs), OpenAL Soft (LÖVE),
#    SDL (SDL_mixer and most ports) - with ChaOS's ALSA helper preloaded,
#    both the one built from source and the one that ships
#    (dist/brick/libchaos-alsafix.so), to ALSA's null device through plug's
#    rate converter, as the Brick's mixer converts.
# 2. What a port's default device really is, with the Brick's alsa.conf and
#    /etc/asound.conf and the ALSA_CONFIG_PATH the launcher gives it
#    (sd/brick/launch.sh), against what run.sh's log says it plays through.
#    run.sh said "straight to the hardware" for a year of releases that played
#    through the mixer: ALSA reads /etc/asound.conf from alsa.conf's hooks,
#    after every file named in ALSA_CONFIG_PATH (2026-11-26).
#
#   tools/portaudio-check.sh BUILD_DIR
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
B=$1
[ -n "$B" ] || { echo "usage: tools/portaudio-check.sh BUILD_DIR" >&2; exit 2; }
F=$ROOT/tools/fixtures/brick-alsa
LIBC=/usr/aarch64-linux-gnu
fail() { echo "portaudio-check: $*" >&2; exit 1; }

for t in aarch64-linux-gnu-gcc qemu-aarch64; do
	command -v $t > /dev/null 2>&1 ||
		fail "needs $t (apt install gcc-aarch64-linux-gnu qemu-user): no check is skipped"
done
[ -x "$LIBC/lib/ld-linux-aarch64.so.1" ] || fail "needs arm64 glibc in $LIBC (gcc-aarch64-linux-gnu)"

rm -rf "$B"
mkdir -p "$B/lib"
aarch64-linux-gnu-gcc -std=gnu11 -O1 -Wall -Wextra -Werror -o "$B/portaudio-check" "$ROOT/tools/portaudio-check.c" -ldl
# and linked with ALSA, as Doukutsu-rs is: its ALSA among the program's own
aarch64-linux-gnu-gcc -std=gnu11 -O1 -Wall -Wextra -Werror -o "$B/portaudio-check-linked" \
	"$ROOT/tools/portaudio-check.c" -ldl -Wl,--no-as-needed "$F/lib/libasound.so.2"
aarch64-linux-gnu-gcc -std=gnu11 -O2 -Wall -Wextra -Werror -shared -fPIC -o "$B/alsafix-source.so" \
	"$ROOT/tools/alsafix/chaos-alsafix.c" -ldl
cp "$ROOT/dist/brick/libchaos-alsafix.so" "$B/alsafix-shipped.so"
tar xJf "$ROOT/dist/brick/portlibs.tar.xz" -C "$B" usr/lib/libopenal.so.1 usr/lib/libopenal.so.1.24.3 \
	usr/lib/chaos-ports/libSDL2-2.0.so.0 usr/lib/chaos-ports/libSDL2-2.0.so.0.3200.10
cp "$F/lib/libasound.so.2" "$B/lib/"
# Only the fixture's configuration: alsa.conf's hooks would load this
# machine's own (/etc/asound.conf, /etc/alsa/conf.d - pipewire's, on a
# desktop - and ~/.asoundrc), after everything else, and they'd win. They
# point into the build directory instead, /etc/asound.conf at the Brick's
# for step 2 and at nothing for step 1; HOME and XDG_CONFIG_HOME too.
for d in /var/lib/alsa/conf.d /usr/etc/alsa/conf.d /etc/alsa/conf.d; do
	grep -q "\"$d\"" "$F/share/alsa.conf" ||
		fail "the Brick's alsa.conf no longer loads $d as it did: update this check"
done
grep -q '"/etc/asound.conf|||/usr/etc/asound.conf"' "$F/share/alsa.conf" ||
	fail "the Brick's alsa.conf no longer loads /etc/asound.conf as it did: update this check"
hooks() {
	sed -e "s#\"/var/lib/alsa/conf.d\"#\"$B/none\"#" -e "s#\"/usr/etc/alsa/conf.d\"#\"$B/none\"#" \
	    -e "s#\"/etc/alsa/conf.d\"#\"$B/none\"#" \
	    -e "s#\"/etc/asound.conf|||/usr/etc/asound.conf\"#\"$1\"#" "$F/share/alsa.conf"
}
hooks "$B/none" > "$B/alsa-null.conf"
hooks "$F/etc/asound.conf" > "$B/alsa.conf"
mkdir -p "$B/home"
# the Brick's mixer takes 48 kHz; ports ask for 44.1, so plug converts
printf 'pcm.!default { type plug; slave { pcm "null"; rate 48000; format S16_LE; channels 2 } }\n' > "$B/null.conf"
printf '[general]\nfrequency = 44100\n' > "$B/alsoft.conf"

run() {
	qemu-aarch64 -L "$LIBC" -E HOME="$B/home" -E XDG_CONFIG_HOME="$B/home" "$@"
}

for h in source shipped; do
	for way in alsa openal sdl; do
		prog=$B/portaudio-check
		[ $way = alsa ] && prog=$B/portaudio-check-linked
		out=$(run -E LD_PRELOAD="$B/alsafix-$h.so" \
			-E LD_LIBRARY_PATH="$B/lib:$B/usr/lib:$B/usr/lib/chaos-ports" \
			-E ALSA_CONFIG_DIR="$F/share" -E ALSA_CONFIG_PATH="$B/alsa-null.conf:$B/null.conf" \
			-E ALSOFT_CONF="$B/alsoft.conf" -E ALSOFT_LOGLEVEL=0 -E SDL_AUDIODRIVER=alsa \
			"$prog" $way 2>&1) ||
			fail "with the $h helper, $way: $(echo "$out" | grep -v '^\[ALSOFT\]' | tail -3)"
	done
	echo "ok: ALSA linked, OpenAL Soft and SDL all play with the $h ALSA helper"
done

# SDL's sound on a headset in short periods (patch 0009, CHAOS_ALSA_PERIOD_MS
# from sound.sh): bluealsa keeps whatever buffer a port asks for, and PICO-8's
# and Celeste Classic's 4096 frames twice over put their sound a good part of
# a second behind the game on a headset only (2.8.2-test1). Off the headset,
# SDL's own.
sdlrun() {     # [ENV...] -> SDL's stderr
	run -E LD_PRELOAD="$B/alsafix-shipped.so" \
		-E LD_LIBRARY_PATH="$B/lib:$B/usr/lib:$B/usr/lib/chaos-ports" \
		-E ALSA_CONFIG_DIR="$F/share" -E ALSA_CONFIG_PATH="$B/alsa-null.conf:$B/null.conf" \
		-E SDL_AUDIODRIVER=alsa -E PA_SDL_SAMPLES=4096 "$@" "$B/portaudio-check" sdl 2>&1
}
out=$(sdlrun -E CHAOS_ALSA_PERIOD_MS=21) || fail "SDL with short periods: $(echo "$out" | tail -3)"
echo "$out" | grep -q "SDL's sound in periods of 1024 frames, 2 of them, not 4096" ||
	fail "on a headset, SDL kept a port's 4096-frame buffer: $(echo "$out" | tail -3)"
out=$(sdlrun) || fail "SDL: $(echo "$out" | tail -3)"
echo "$out" | grep -q "periods of" && fail "SDL shortened its periods with no headset"
out=$(sdlrun -E CHAOS_ALSA_PERIOD_MS=1000) || fail "SDL: $(echo "$out" | tail -3)"
echo "$out" | grep -q "periods of" && fail "SDL took a period setting out of range"
echo "ok: on a headset SDL plays in short periods, and only there"

# 2. Where a port's sound really goes, as res/ports/sound.sh (run.sh's) sets
# it up: with no headset, with one, and with a sink no headset is behind -
# against what the port's log says. Run in BusyBox's shell and tools, as on
# the Brick, when this machine has BusyBox (CI installs it).
SH=sh
mkdir -p "$B/bb"
if command -v busybox > /dev/null 2>&1; then
	SH="busybox sh"
	for t in sed grep printf cat; do ln -sf "$(command -v busybox)" "$B/bb/$t"; done
fi
# the system's alsa.conf as sound.sh reads it - /etc/asound.conf named as on
# the Brick - with only this machine's own conf.d kept out
hooks '/etc/asound.conf|||/usr/etc/asound.conf' > "$B/alsa-brick.conf"
mac=A8_F5_E1_4A_93_71
printf 'pcm.bt_%s {\n    type bluealsa\n    device "%s"\n    profile "a2dp"\n}\n' \
	"$mac" "$(echo $mac | tr _ :)" > "$B/asoundrc-headset"
: > "$B/asoundrc"     # the launcher's .asoundrc, as it is with no headset paired

# sound.sh's choice, then the default device ALSA resolves with it
port_sound() {     # SINK_NAME ASOUNDRC [STUBS] -> "said:got"
	rm -f "$B/chaos-ports-alsa.conf" "$B/chaos-ports-headset.conf"
	out=$(PATH="$B/bb:${3:+$3:}$PATH" ALSA_CONFIG_PATH="$B/alsa.conf:$2" $SH -c \
		'. "$0" && chaos_port_sound "$1" "$2" "$3" "$4" && echo "PATH=$ALSA_CONFIG_PATH"' \
		"$ROOT/res/ports/sound.sh" "$1" "$2" "$B/alsa-brick.conf" "$B") || fail "sound.sh failed: $out"
	said=$(echo "$out" | sed -n 's/^ChaOS: sound through //p')
	path=$(echo "$out" | sed -n 's/^PATH=//p')
	# the device's /etc/asound.conf is the fixture's here (qemu-user can't
	# redirect alsa.conf's access() to it)
	[ -f "$B/chaos-ports-alsa.conf" ] &&
		sed -i "s#\"/etc/asound.conf|||/usr/etc/asound.conf\"#\"$F/etc/asound.conf\"#" "$B/chaos-ports-alsa.conf"
	got=$(run -E LD_LIBRARY_PATH="$B/lib" -E ALSA_CONFIG_DIR="$F/share" \
		-E ALSA_CONFIG_PATH="$path" "$B/portaudio-check" default 2>&1) ||
		fail "ALSA's configuration didn't load: $got"
	echo "$said:$got"
}

[ "$(port_sound "" "$B/asoundrc")" = "the shared mixer:mixer" ] ||
	fail "no headset: $(port_sound "" "$B/asoundrc") (the log's word, then where it plays)"
echo "ok: with no headset, a port plays through the shared mixer, as its log says"

r=$(port_sound "bt_$mac" "$B/asoundrc-headset")
[ "$r" = "the Bluetooth headset:bt_$mac" ] || fail "a headset: $r"
grep -q "$mac\|$(echo $mac | tr _ :)" "$ROOT/res/ports/sound.sh" && fail "a headset's address in sound.sh"
echo "ok: with a headset, a port plays through it, as its log says"

# bluealsa's list, as on the Brick: the headset's A2DP stream there, or not
# yet (connected, no stream: the mixer, not a device that opens nothing)
mkdir -p "$B/a2dp" "$B/noa2dp"
printf '#!/bin/sh\necho "hci0: %s [Headset], trusted audio-headset"\necho "  A2DP (SBC): S16_LE 2 channels 48000 Hz"\n' \
	"$(echo $mac | tr _ :)" > "$B/a2dp/bluealsa-aplay"
printf '#!/bin/sh\necho "hci0: %s [Headset], trusted audio-headset"\n' \
	"$(echo $mac | tr _ :)" > "$B/noa2dp/bluealsa-aplay"
chmod 755 "$B/a2dp/bluealsa-aplay" "$B/noa2dp/bluealsa-aplay"
r=$(port_sound "bt_$mac" "$B/asoundrc-headset" "$B/a2dp")
[ "$r" = "the Bluetooth headset:bt_$mac" ] || fail "a headset with its stream: $r"
r=$(port_sound "bt_$mac" "$B/asoundrc-headset" "$B/noa2dp")
[ "$r" = "the shared mixer:mixer" ] || fail "a headset with no stream yet: $r"
echo "ok: only a headset whose stream is there; one without keeps the mixer"

# What the headset is opened at, whatever the port asks: its stream's own
# format, channels and rate (bluealsa-cli), else 48 kHz stereo as Muse and
# the emulator open it. Asked for a port's own rate or mono, bluealsa changed
# the headset's codec configuration, which dropped and reconnected it and
# failed: SDL's PICO-8 and Celeste Classic, 2.8.1-test2 on a Brick.
params() {     # STUBS -> "FORMAT CHANNELS RATE" the default device asks for
	rm -f "$B/chaos-ports-alsa.conf" "$B/chaos-ports-headset.conf"
	out=$(PATH="$B/bb:$1:$PATH" ALSA_CONFIG_PATH="$B/alsa.conf:$B/asoundrc-headset" $SH -c \
		'. "$0" && chaos_port_sound "$1" "$2" "$3" "$4" && echo "PATH=$ALSA_CONFIG_PATH"' \
		"$ROOT/res/ports/sound.sh" "bt_$mac" "$B/asoundrc-headset" "$B/alsa-brick.conf" "$B") || fail "sound.sh failed: $out"
	path=$(echo "$out" | sed -n 's/^PATH=//p')
	sed -i "s#\"/etc/asound.conf|||/usr/etc/asound.conf\"#\"$F/etc/asound.conf\"#" "$B/chaos-ports-alsa.conf"
	run -E LD_LIBRARY_PATH="$B/lib" -E ALSA_CONFIG_DIR="$F/share" \
		-E ALSA_CONFIG_PATH="$path" "$B/portaudio-check" slave 2>&1
}
mkdir -p "$B/cli"
cp "$B/a2dp/bluealsa-aplay" "$B/cli/"
printf '#!/bin/sh\ncase "$1" in\nlist-pcms) echo /org/bluealsa/hci0/dev_%s/a2dpsrc/sink ;;\ninfo) printf "Device: x\\nTransport: A2DP-source\\nMode: sink\\nFormat: S16_LE\\nChannels: 2\\nSampling: 44100 Hz\\n" ;;\nesac\n' "$mac" > "$B/cli/bluealsa-cli"
chmod 755 "$B/cli/bluealsa-cli"
r=$(PATH="$B/bb:$B/cli:$PATH" ALSA_CONFIG_PATH="$B/alsa.conf:$B/asoundrc-headset" $SH -c \
	'. "$0" && chaos_port_sound "$1" "$2" "$3" "$4" > /dev/null && echo "ms=$CHAOS_ALSA_PERIOD_MS"' \
	"$ROOT/res/ports/sound.sh" "bt_$mac" "$B/asoundrc-headset" "$B/alsa-brick.conf" "$B")
[ "$r" = "ms=21" ] || fail "sound.sh didn't ask SDL for short periods on a headset: $r"
r=$(CHAOS_ALSA_PERIOD_MS=21 PATH="$B/bb:$B/cli:$PATH" $SH -c \
	'. "$0" && chaos_port_sound "" "$1" "$2" "$3" > /dev/null && echo "ms=$CHAOS_ALSA_PERIOD_MS"' \
	"$ROOT/res/ports/sound.sh" "$B/asoundrc-headset" "$B/alsa-brick.conf" "$B")
[ "$r" = "ms=" ] || fail "sound.sh left short periods set for the mixer: $r"
r=$(params "$B/cli")
[ "$r" = "S16_LE 2 44100" ] || fail "the headset's own 44.1 kHz isn't what it's opened at: $r"
r=$(params "$B/a2dp")
[ "$r" = "S16_LE 2 48000" ] || fail "with no bluealsa-cli, the headset isn't opened at 48 kHz stereo: $r"
printf '#!/bin/sh\ncase "$1" in\nlist-pcms) echo /org/bluealsa/hci0/dev_%s/a2dpsrc/sink ;;\ninfo) printf "Format: S16_LE; rm -rf /\\nChannels: 9\\nSampling: lots Hz\\n" ;;\nesac\n' "$mac" > "$B/cli/bluealsa-cli"
r=$(params "$B/cli")
[ "$r" = "S16_LE 2 48000" ] || fail "an answer that isn't a format, channels or rate was used: $r"
echo "ok: the headset is opened at its own format and rate, whatever the port asks, else 48 kHz stereo"

# 3. The follow plugin (tools/alsafollow/chaos-follow.c, ChaOS 2.8.14-test):
# given, the port's default is it, with or without a headset, the headset's
# name and Audio Output's word (CHAOS_PORT_FOLLOW) in its configuration, and
# the log says so; not there, or a system with no mixer to fall back on, as
# before. make check-portfollow plays it.
touch "$B/follow.so"
follow() {     # SINK ASOUNDRC PLUGIN [ENV] -> "said:got", $B/chaos-ports-follow.conf
	rm -f "$B/chaos-ports-alsa.conf" "$B/chaos-ports-follow.conf" "$B/chaos-ports-headset.conf"
	out=$(env $4 CHAOS_ASOUND_CONF="${ASOUND:-$F/etc/asound.conf}" PATH="$B/bb:$B/a2dp:$PATH" ALSA_CONFIG_PATH="$B/alsa.conf:$2" $SH -c \
		'. "$0" && chaos_port_sound "$1" "$2" "$3" "$4" "$5" && echo "PATH=$ALSA_CONFIG_PATH"' \
		"$ROOT/res/ports/sound.sh" "$1" "$2" "$B/alsa-brick.conf" "$B" "$3") || fail "sound.sh failed: $out"
	echo "$out" | sed -n 's/^ChaOS: sound through //p'
}
r=$(follow "" "$B/asoundrc" "$B/follow.so" CHAOS_PORT_FOLLOW=1)
[ "$r" = "the shared mixer, to a headset that connects" ] || fail "the plugin, no headset: $r"
grep -q 'headset ""' "$B/chaos-ports-follow.conf" && grep -q 'follow 1' "$B/chaos-ports-follow.conf" &&
	grep -q "lib \"$B/follow.so\"" "$B/chaos-ports-follow.conf" && grep -q 'pcm "chaos_follow"' "$B/chaos-ports-follow.conf" ||
	fail "the plugin's configuration, no headset: $(cat "$B/chaos-ports-follow.conf")"
grep -q "chaos-ports-follow.conf" "$B/chaos-ports-alsa.conf" || fail "the plugin's configuration isn't loaded"
# no headset and Audio Output not saying follow (Speaker, a cable): it could
# never move, so the mixer as before, nothing in between (the review)
r=$(follow "" "$B/asoundrc" "$B/follow.so")
[ "$r" = "the shared mixer" ] && [ ! -f "$B/chaos-ports-follow.conf" ] ||
	fail "no headset, no follow, and the plugin is put in between: $r"
# on a headset with follow off, it is (to leave a headset that drops), as
# headset_* says its own format; and its plug is defined
r=$(follow "bt_$mac" "$B/asoundrc-headset" "$B/follow.so")
[ "$r" = "the Bluetooth headset, to the mixer if it drops" ] && grep -q 'follow 0' "$B/chaos-ports-follow.conf" &&
	grep -q 'headset_rate 48000' "$B/chaos-ports-follow.conf" && grep -q 'pcm.chaos_headset' "$B/chaos-ports-follow.conf" ||
	fail "on a headset with follow off: $r"
r=$(follow "bt_$mac" "$B/asoundrc-headset" "$B/follow.so" CHAOS_PORT_FOLLOW=1)
[ "$r" = "the Bluetooth headset, to the mixer if it drops" ] && grep -q "headset \"bt_$mac\"" "$B/chaos-ports-follow.conf" ||
	fail "the plugin, on a headset: $r"
r=$(follow "bt_$mac" "$B/asoundrc" "$B/follow.so" CHAOS_PORT_FOLLOW=1)
[ "$r" = "the shared mixer, to a headset that connects" ] && grep -q 'headset ""' "$B/chaos-ports-follow.conf" ||
	fail "a headset not in .asoundrc was named to the plugin: $r"
r=$(follow "bt_$mac" "$B/asoundrc-headset" "$B/none.so")
[ "$r" = "the Bluetooth headset" ] && [ ! -f "$B/chaos-ports-follow.conf" ] || fail "no plugin there: not as before: $r"
printf 'pcm.!default { type hw; card 0 }\n' > "$B/asound-nomixer.conf"
r=$(ASOUND="$B/asound-nomixer.conf" follow "bt_$mac" "$B/asoundrc-headset" "$B/follow.so")
[ "$r" = "the Bluetooth headset" ] && [ ! -f "$B/chaos-ports-follow.conf" ] || fail "a system with no mixer: not as before: $r"
echo "ok: with the follow plugin, a port's default is it, headset or not; without it, as before"

# a sink whose PCM the launcher's .asoundrc doesn't have (unpaired since), and
# one that isn't a PCM's name at all: the mixer, not a device that can't open
r=$(port_sound "bt_$mac" "$B/asoundrc")
[ "$r" = "the shared mixer:mixer" ] || fail "a sink with no PCM: $r"
r=$(port_sound "bt_x\"; touch $B/owned #" "$B/asoundrc-headset")
[ "$r" = "the shared mixer:mixer" ] && [ ! -e "$B/owned" ] || fail "a sink that isn't a name: $r"
echo "ok: a headset that can't be opened, or a name that isn't one, keeps the mixer"

# and run.sh asks sound.sh, and sets nothing of ALSA's itself
grep -q '^	chaos_port_sound "$CHAOS_PORT_SINK" ' "$ROOT/res/ports/run.sh" || fail "run.sh doesn't ask sound.sh with the launcher's choice"
grep -Eq '^[^#]*ALSA_CONFIG_PATH=' "$ROOT/res/ports/run.sh" &&
	fail "run.sh sets ALSA_CONFIG_PATH itself: this check doesn't read what that gives a port"
grep -q 'res/ports/sound.sh' "$ROOT/tools/chaos-image.sh" || fail "the card image doesn't carry sound.sh"
# a Weston port, or one with its own libasound, is never sent to a headset
grep -q 'grep -q weston "$PORT"' "$ROOT/res/ports/run.sh" && grep -q "libasound.so\*" "$ROOT/res/ports/run.sh" ||
	fail "run.sh sends Weston ports, or ports with their own libasound, to a headset"
echo "ok: run.sh's sound is sound.sh's"

# 3. PICO-8 (ChaOS 2.8.1): its run.sh asks the same sound.sh, from ports/
# beside it on the card. Its real run.sh, with a stand-in engine that says
# what ALSA was given, against where ALSA then really plays.
p8() {     # SINK ASOUNDRC [STUBS] -> "said:got"
	P=$B/p8
	rm -rf "$P" && mkdir -p "$P/card/PICO-8" "$P/ud" "$P/tmp"
	printf '#!/bin/sh\necho "ENGINE ALSA_CONFIG_PATH=$ALSA_CONFIG_PATH"\n' > "$P/card/PICO-8/pico8_64"
	chmod 755 "$P/card/PICO-8/pico8_64"
	cp "$2" "$P/ud/.asoundrc"
	PATH="$B/bb:${3:+$3:}$PATH" CHAOS_CARD="$P/card" CHAOS_USERDATA="$P/ud" \
		CHAOS_PORT_SINK="$1" CHAOS_ALSA_CONF="$B/alsa-brick.conf" TMPDIR="$P/tmp" \
		ALSA_CONFIG_PATH="$B/alsa.conf:$P/ud/.asoundrc" \
		$SH "$ROOT/res/pico8/run.sh" cart.p8 > /dev/null 2>&1 || fail "PICO-8's run.sh failed: $(tail -3 "$P/ud/pico-8/last.log")"
	log=$P/ud/pico-8/last.log
	said=$(sed -n 's/^ChaOS: sound through //p' "$log")
	path=$(sed -n 's/^ENGINE ALSA_CONFIG_PATH=//p' "$log")
	[ -f "$P/tmp/chaos-ports-alsa.conf" ] &&
		sed -i "s#\"/etc/asound.conf|||/usr/etc/asound.conf\"#\"$F/etc/asound.conf\"#" "$P/tmp/chaos-ports-alsa.conf"
	got=$(run -E LD_LIBRARY_PATH="$B/lib" -E ALSA_CONFIG_DIR="$F/share" \
		-E ALSA_CONFIG_PATH="$path" "$B/portaudio-check" default 2>&1) ||
		fail "PICO-8: ALSA's configuration didn't load: $got"
	echo "$said:$got"
}
r=$(p8 "" "$B/asoundrc")
[ "$r" = "the shared mixer:mixer" ] || fail "PICO-8, no headset: $r"
r=$(p8 "bt_$mac" "$B/asoundrc-headset" "$B/a2dp")
[ "$r" = "the Bluetooth headset:bt_$mac" ] || fail "PICO-8, a headset: $r"
r=$(p8 "bt_$mac" "$B/asoundrc-headset" "$B/noa2dp")
[ "$r" = "the shared mixer:mixer" ] || fail "PICO-8, a headset with no stream yet: $r"
grep -q 'res/pico8/run.sh' "$ROOT/tools/chaos-image.sh" && grep -q 'res/ports/sound.sh' "$ROOT/tools/chaos-image.sh" ||
	fail "the card image doesn't carry PICO-8's run.sh and sound.sh"
# SDL closes the sound device and opens it again as it starts; without
# bluealsa's keep-alive that open waited on the headset (PICO-8 hung, an SDL
# port loaded slowly with no sound: 2.8.1-test1 on a Brick). The image
# starts bluealsa with it (tools/chaos-image.sh); this run can't play to a
# headset, so it only checks that it stays there.
grep -q -- '--a2dp-volume --keep-alive=5' "$ROOT/tools/chaos-image.sh" ||
	fail "the image no longer starts bluealsa with --keep-alive: SDL waits on the headset without it"
echo "ok: PICO-8 plays through a headset with its stream there, else the shared mixer, as its log says"
