# SPDX-License-Identifier: GPL-3.0-or-later
# ChaOS: where a port's sound goes. Sourced by run.sh; tools/portaudio-check.sh
# runs the same function against the Brick's own ALSA configuration.
#
#   chaos_port_sound SINK ASOUNDRC SYSTEM_ALSA_CONF WORK_DIR [FOLLOW_PLUGIN]
#
# SINK: the headset's PCM, its name in ASOUNDRC (bt-alsa.sh's), when the
# launcher sends the system's sound to one (CHAOS_PORT_SINK: Audio Output,
# a cable and the connected headset decided as for games and Muse,
# src/audioout.h), else empty: the shared mixer, ALSA's default from
# /etc/asound.conf.
#
# How: ALSA reads every file in ALSA_CONFIG_PATH first and alsa.conf's hooks
# after, and those load /etc/asound.conf, whose `default` is the mixer - so a
# `default` in ALSA_CONFIG_PATH never wins (run.sh's "straight to the
# hardware" never took, 2.7.9-test5 to 2.8.0-test4). The headset's is put in
# the hooks themselves, after /etc/asound.conf: the system's alsa.conf with
# one more file in its load list, written to WORK_DIR each time, so it is
# always the system's own. Not ~/.asoundrc, which the hooks also load last:
# a port that sets HOME for itself would lose it.
#
# FOLLOW_PLUGIN (ChaOS 2.8.14-test): the ALSA plugin that moves the sound
# while the port runs (tools/alsafollow/chaos-follow.c), from a headset that
# drops to the mixer, and from the mixer to a headset that connects when the
# launcher says the player's Audio Output allows it (CHAOS_PORT_FOLLOW=1).
# Until then a port kept what it started with: on a headset that dropped, it
# played into nothing until quit. Given, and where the system's
# /etc/asound.conf (CHAOS_ASOUND_CONF; it, CHAOS_BTSINK, the launcher's
# /tmp/tortos_btsink, and CHAOS_BTSYS, the kernel's /sys/class/bluetooth, are
# a check's stand-ins) has the mixer, the
# port's default is that plugin, either way; without, as before.
#
# Says on stdout which it chose, for the port's log, never the headset's name
# or address, and in CHAOS_SOUND (headset or mixer). Sets ALSA_CONFIG_PATH
# for the headset or the plugin; leaves it as the launcher gave it otherwise.
chaos_port_sound() {
	CHAOS_SOUND_FOLLOWS=
	_sink=$1
	case "$_sink" in
	bt_*) ;;
	*) _sink= ;;
	esac
	# a name of letters, digits and _ only, and defined where ALSA will read
	# it: anything else is no headset to send to
	case "$_sink" in *[!A-Za-z0-9_]*) _sink= ;; esac
	# and its audio stream there already: a headset connected without one
	# opens nothing, and the port would have no sound at all, where the
	# mixer always opens. bluealsa lists each device's PCMs under its own
	# line (launch.sh's bt_a2dp_ready); without bluealsa-aplay, not asked.
	if [ -n "$_sink" ] && command -v bluealsa-aplay > /dev/null 2>&1; then
		_mac=$(echo "${_sink#bt_}" | tr _ :)
		bluealsa-aplay -l 2> /dev/null |
			awk -v m="$_mac" '/^hci/ { on = index($0, m) > 0 } on && /A2DP/ { f = 1 } END { exit !f }' ||
			_sink=
		unset _mac
	fi
	# The headset's stream as it is now (bluealsa-cli: its format, channels
	# and rate), what the plug below gives it whatever the port asks: a port
	# asking for its own rate or mono had bluealsa change the headset's codec
	# configuration for it, which dropped and reconnected the headset and
	# failed ("Couldn't change BlueALSA PCM configuration", SDL's PICO-8 and
	# Celeste Classic, 2.8.1-test2 on a Brick); Muse and the emulator open it
	# at 48 kHz stereo, and so does the plug when bluealsa-cli says nothing.
	_fmt=S16_LE _ch=2 _rate=48000
	if [ -n "$_sink" ] && command -v bluealsa-cli > /dev/null 2>&1; then
		_pcm=$(bluealsa-cli list-pcms 2> /dev/null | grep "/dev_${_sink#bt_}/a2dpsrc/sink\$" | head -n 1)
		if [ -n "$_pcm" ]; then
			_info=$(bluealsa-cli info "$_pcm" 2> /dev/null)
			_v=$(echo "$_info" | sed -n 's/^Format: \([A-Z0-9_]*\)$/\1/p' | head -n 1)
			[ -n "$_v" ] && _fmt=$_v
			_v=$(echo "$_info" | sed -n 's/^Channels: \([12]\)$/\1/p' | head -n 1)
			[ -n "$_v" ] && _ch=$_v
			_v=$(echo "$_info" | sed -n 's/^Sampling: \([0-9][0-9]*\) Hz$/\1/p' | head -n 1)
			[ -n "$_v" ] && _rate=$_v
		fi
		unset _pcm _info _v
	fi
	[ -n "$_sink" ] && ! grep -q "^pcm\.$_sink {" "$2" 2> /dev/null && _sink=
	_follow=0
	[ "${CHAOS_PORT_FOLLOW:-0}" = 1 ] && _follow=1
	# ChaOS (2026-12-16): on the Brick Pro the plugin also lets the speaker
	# go while the port plays only silence (chaos-follow.c, quiet_ms): its
	# amp turns the board's noise into a squelch whenever the codec plays,
	# silence too (PortMaster's menus, a port loading). CHAOS_DT_MODEL is a
	# check's stand-in; CHAOS_PORT_QUIET_MS, for dialing it in (2000).
	# 2 s: at 1 s a port whose sounds come further apart had the speaker
	# closed and opened around each (the review). Only with a plugin that
	# knows quiet_ms: an older one, left by an update cut short, ignores it,
	# and the log would say what didn't happen.
	# Off since the Pro's kernel gates its amp itself (patch 0060,
	# 2026-12-17): the plugin's closing and opening of the speaker only
	# risked a pop. Still there for dialing in, with CHAOS_PORT_QUIET_MS.
	_quiet=0
	if [ -n "${CHAOS_PORT_QUIET_MS:-}" ] &&
	   tr -d '\000' 2> /dev/null < "${CHAOS_DT_MODEL:-/proc/device-tree/model}" | grep -q 'Brick Pro' &&
	   [ -n "$5" ] && grep -q quiet_ms "$5" 2> /dev/null; then
		_quiet=$CHAOS_PORT_QUIET_MS
		case "$_quiet" in ''|*[!0-9]*) _quiet=2000 ;; esac
	fi
	# only where it can do something: a headset to leave, or one it may go
	# to, or the Pro's speaker to let go. With none (Audio Output Speaker, a
	# cable, on a Brick) the mixer as before, nothing in between (the
	# review, 2026-12-11)
	if [ -n "$5" ] && [ -f "$5" ] && { [ "$_follow" = 1 ] || [ -n "$_sink" ] || [ "$_quiet" != 0 ]; } &&
	   grep -q '^pcm\.mixer' "${CHAOS_ASOUND_CONF:-/etc/asound.conf}" 2> /dev/null &&
	   sed "s#^\([[:space:]]*\)\"/etc/asound.conf|||/usr/etc/asound.conf\"\$#&\n\1\"$4/chaos-ports-follow.conf\"#" \
	       "$3" > "$4/chaos-ports-alsa.conf" &&
	   grep -q "\"$4/chaos-ports-follow.conf\"" "$4/chaos-ports-alsa.conf" &&
	   { printf 'pcm_type.chaosfollow {\n    lib "%s"\n}\n' "$5"
	     printf 'pcm.chaos_speaker {\n    type plug\n    slave.pcm "mixer"\n}\n'
	     # a headset at its own format, channels and rate (the plugin names
	     # them): bluealsa takes any other rate as a change of the headset's
	     # codec configuration, which dropped and reconnected it (2.8.1-test2)
	     printf 'pcm.chaos_headset {\n    @args [ PCM FORMAT CHANNELS RATE ]\n    @args.PCM { type string }\n    @args.FORMAT { type string }\n    @args.CHANNELS { type integer }\n    @args.RATE { type integer }\n    type plug\n    slave {\n        pcm $PCM\n        format $FORMAT\n        channels $CHANNELS\n        rate $RATE\n    }\n}\n'
	     printf 'pcm.chaos_follow {\n    type chaosfollow\n    headset "%s"\n    headset_format "%s"\n    headset_channels %s\n    headset_rate %s\n    speaker "chaos_speaker"\n    via "chaos_headset"\n    sinkfile "%s"\n    btsys "%s"\n    follow %s\n    rate %s\n    channels %s\n%s\n}\n' \
	         "$_sink" "$_fmt" "$_ch" "$_rate" "${CHAOS_BTSINK:-/tmp/tortos_btsink}" \
	         "${CHAOS_BTSYS:-/sys/class/bluetooth}" "$_follow" "$_rate" "$_ch" \
	         "$([ "$_quiet" != 0 ] && echo "    quiet_ms $_quiet")"
	     printf 'pcm.!default {\n    type plug\n    slave {\n        pcm "chaos_follow"\n        format S16_LE\n        channels %s\n        rate %s\n    }\n}\n' "$_ch" "$_rate"
	   } > "$4/chaos-ports-follow.conf"; then
		export ALSA_CONFIG_PATH="$4/chaos-ports-alsa.conf:$2"
		rm -f "$4/chaos-ports-headset.conf"
		CHAOS_SOUND_FOLLOWS=1        # for run.sh's watch: it may move
		if [ -n "$_sink" ]; then
			CHAOS_SOUND=headset
			export CHAOS_ALSA_PERIOD_MS=21
			echo "ChaOS: sound through the Bluetooth headset, to the mixer if it drops"
		else
			unset CHAOS_ALSA_PERIOD_MS
			CHAOS_SOUND=mixer
			if [ "$_follow" = 1 ]; then echo "ChaOS: sound through the shared mixer, to a headset that connects"
			else echo "ChaOS: sound through the shared mixer"; fi
			if [ "$_quiet" != 0 ]; then echo "ChaOS: the speaker let go while the port is quiet (${_quiet} ms)"; fi
		fi
	elif [ -n "$_sink" ] && grep -q "^pcm\.$_sink {" "$2" 2> /dev/null &&
	   sed "s#^\([[:space:]]*\)\"/etc/asound.conf|||/usr/etc/asound.conf\"\$#&\n\1\"$4/chaos-ports-headset.conf\"#" \
	       "$3" > "$4/chaos-ports-alsa.conf" &&
	   grep -q "\"$4/chaos-ports-headset.conf\"" "$4/chaos-ports-alsa.conf" &&
	   printf 'pcm.!default {\n    type plug\n    slave {\n        pcm "%s"\n        format %s\n        channels %s\n        rate %s\n    }\n}\n' \
	       "$_sink" "$_fmt" "$_ch" "$_rate" > "$4/chaos-ports-headset.conf"; then
		export ALSA_CONFIG_PATH="$4/chaos-ports-alsa.conf:$2"
		CHAOS_SOUND=headset
		# and in short periods: bluealsa keeps whatever buffer a port
		# asks for, where the mixer caps it, and SDL's (PICO-8's and
		# Celeste Classic's, 4096 frames twice over) put the sound a
		# good part of a second behind the game on a headset only
		# (2.8.2-test1). SDL's patch 0009 reads this (res/ports/sdl2).
		export CHAOS_ALSA_PERIOD_MS=21
		echo "ChaOS: sound through the Bluetooth headset"
	else
		unset CHAOS_ALSA_PERIOD_MS
		CHAOS_SOUND=mixer
		echo "ChaOS: sound through the shared mixer"
	fi
	unset _sink _fmt _ch _rate _follow _quiet
}
