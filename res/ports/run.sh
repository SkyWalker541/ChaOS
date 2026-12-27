#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
#
# ChaOS: runs one port (src/ports.h). The launcher starts this in a process
# group of its own and ends the group on power or Select+Start held.
#
#   run.sh <the port's script>
#
# CHAOS_USERDATA comes from the launcher. What the port prints goes to
# <userdata>/ports/last.log, the one place to look when a port won't start.

PORT="$1"
HERE=$(cd "$(dirname "$0")" && pwd)
PM=/roms/ports/PortMaster

# pkill and pgrep, which PortMaster's funcs.txt uses and BusyBox lacks
# and GNU's find, grep, tar and sha256sum, for what BusyBox's can't do
# (tools/build-portset.sh)
export PATH="$HERE/bin:/usr/lib/chaos-ports/tools:$PATH"
export HOME="$CHAOS_USERDATA/ports/home"
export XDG_DATA_HOME="$HOME/.local/share"
export XDG_CONFIG_HOME="$HOME/.config"
mkdir -p "$XDG_DATA_HOME" "$XDG_CONFIG_HOME"
# A PortMaster from before its new device probe (2026.06 and older) takes the
# Brick for a Smart Pro, 1280x720 with two sticks, unless told by name. Only
# then, and only a Brick: it knows no Brick Pro, and a newer one probes right
_dev="$XDG_CONFIG_HOME/.DEVICE"
if [ -z "$CHAOS_STICKS" ] && grep -q '^DEVICE_INFO_VERSION="0\.1\.' "$PM/device_info.txt" 2> /dev/null; then
	echo trimui-brick > "$_dev"
elif [ "$(cat "$_dev" 2> /dev/null)" = trimui-brick ]; then
	rm -f "$_dev"
fi

# At most 8 MB of it written: a port that prints an error in a loop wrote
# 231 MB to the card while it ran (Doukutsu-rs, ALSA errors after its sound
# died, 2.7.9-test3), card writes the game waited on and a log Download logs
# then choked on. What comes after is read and dropped, so the port is never
# blocked or cut off by a full pipe. Flushed line by line until then, so a
# crash still leaves its last words.
fifo=/tmp/chaos-port-log.$$
rm -f "$fifo"
if mkfifo "$fifo" 2> /dev/null; then
	awk -v max=8388608 '{
		if (n <= max) { n += length($0) + 1; print; fflush() }
		else if (!said) { print "[ChaOS: the log stops here, at 8 MB; the port goes on]"; fflush(); said = 1 }
	}' < "$fifo" > "$CHAOS_USERDATA/ports/last.log" 2>&1 &
	exec > "$fifo" 2>&1
	rm -f "$fifo"
else
	exec > "$CHAOS_USERDATA/ports/last.log" 2>&1
fi
# ChaOS's own version is in CHAOS; VERSION is the one the updater compares
# and can lag (it said 2.7.8 on a 2.7.9-test5 card)
# (for mod_ChaOS.txt, which tells PortMaster and ports)
CHAOS_VERSION=$(cat "$HERE/../CHAOS" 2>/dev/null || cat "$HERE/../VERSION" 2>/dev/null)
export CHAOS_VERSION
echo "ChaOS $CHAOS_VERSION: $PORT"
date

# The Brick's pad for SDL, by position (see mod_ChaOS.txt): with SDL's
# checksum of the name and without, as SDL matches either
# Positional, as PortMaster and NextUI lay a pad out (their Xbox layout):
# nothing remapped. The d-pad was the left stick as well until 2.7.9-test5;
# ChaOS forces no mapping of its own on ports now, so a port gets the d-pad
# as a d-pad, as PortMaster expects on a device with no stick (Aquilus's
# "defaults aren't great", 2026-11-26).
# The Brick Pro's sticks are SDL's sticks too: CHAOS_STICKS, set by ChaOS from
# Calibrate Sticks ("leftx:a0,lefty:a1,..." - src/portsticks.h), empty on a
# Brick
# Controls Layout (src/padlayout.h): Xbox, by position, unless ChaOS says
# Nintendo (CHAOS_PAD_LAYOUT), where A is a - as PortMaster's own menus have
# it always, so they choose with A as ChaOS's do
if [ "$CHAOS_PAD_LAYOUT" = nintendo ]; then F="a:b0,b:b1,x:b2,y:b3"; else F="a:b1,b:b0,x:b3,y:b2"; fi
M="$F,back:b8,start:b9,guide:b10,leftshoulder:b4,rightshoulder:b5,lefttrigger:b6,righttrigger:b7,leftstick:b11,rightstick:b12,dpup:b13,dpdown:b14,dpleft:b15,dpright:b16,${CHAOS_STICKS}platform:Linux,"
CHAOS_PAD="19001eec427269636b2047616d657000,Brick Gamepad,$M
19000000427269636b2047616d657000,Brick Gamepad,$M"
export CHAOS_PAD
export SDL_GAMECONTROLLERCONFIG="$CHAOS_PAD"

# SDL for ports: the Brick's own with one change, so that it finds a
# keyboard with no udev, and one made after the game starts - which is how a
# port's buttons arrive, as keys on gptokeyb's virtual keyboard
# (res/ports/sdl2, tools/build-portlibs.sh). Ahead of the system's; a port
# that brings an SDL of its own puts that ahead of both.
# What else ports expect a system to have is in /usr/lib (dist/brick/portset),
# found by any program whatever its script does to this path.
export LD_LIBRARY_PATH="/usr/lib/chaos-ports${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
# and a library the player put in .userdata's ports/lib, if there is one
if [ -n "$(ls -A "$CHAOS_USERDATA/ports/lib" 2> /dev/null)" ]; then
	export LD_LIBRARY_PATH="$LD_LIBRARY_PATH:$CHAOS_USERDATA/ports/lib"
	echo "ChaOS: with the libraries in ports/lib too: $(ls "$CHAOS_USERDATA/ports/lib" | tr '\n' ' ')"
fi
# and last, for a port that runs on Weston, libudev-zero (lib/,
# tools/build-libudev.sh), which Weston's libinput needs. Not for every port:
# an SDL that finds a libudev uses it to find the pad and the keyboard
# gptokeyb makes, and libudev-zero's guesses aren't the Brick's own scan, so
# with it on every port's path ports lost their buttons (Undertale's title
# screen, PortMaster's app) in 2.7.9-test3 (2026-11-26)
# And for two that are linked with libudev, so can't start without one:
# OpenLara (Tomb Raider) and Moonlight
if [ -f "$PORT" ] && grep -Eq 'weston|/ports/(tombraider1|moonlightnew)' "$PORT" 2> /dev/null; then
	export LD_LIBRARY_PATH="$LD_LIBRARY_PATH:$HERE/lib"
fi
# The text console most ports write "Loading..." to and clear (/dev/tty0, and
# /dev/tty1): the Brick has none, so each line was an error in the port's log,
# or, written with >, made a plain file in memory that a game copying its
# output there filled for as long as it ran. Nowhere, then. Not for a Weston
# port: libseat takes a tty0 there for a virtual terminal it can switch.
if ! { [ -f "$PORT" ] && grep -q weston "$PORT" 2> /dev/null; }; then
	for t in /dev/tty0 /dev/tty1; do
		[ -c "$t" ] || ln -sfn null "$t" 2> /dev/null
	done
else
	for t in /dev/tty0 /dev/tty1; do
		[ -L "$t" ] || [ -f "$t" ] && rm -f "$t"
	done
fi
# Weston's seat daemon (PortMaster's weston_pkg) ties its seat to a virtual
# terminal unless told not to; the Brick has none (no /dev/tty0), so it never
# made Weston's session active and refused it every input device: Switchfin,
# The Brainvore and Pixel Wheels stopped on "failed to create compositor
# backend" (2026-11-26)
export SEATD_VTBOUND=0
# .NET (PortMaster's dotnet runtime) stops at once without ICU ("Couldn't find
# a valid ICU package", Lasagna Boy Classic's patcher, 2026-11-26). ICU 66 is
# in the system now (dist/brick/portset), so games get real languages and
# dates; without it, invariant culture, as Microsoft says.
[ -e /usr/lib/libicuuc.so.66 ] || export DOTNET_SYSTEM_GLOBALIZATION_INVARIANT=1
# Cuphead's script sets the game up as 32-bit wherever there are 32-bit
# libraries, and as 64-bit elsewhere. ChaOS has the libraries now, but its
# 64-bit build is the one that draws on the Brick's driver directly, and what
# players' cards have
export CUPHEAD_ROUTE=64
# A port's sound goes where a game's and Muse's do: the Bluetooth headset
# when one is connected, else the shared mixer, ALSA's default
# (/etc/asound.conf). sound.sh says how, and why ALSA_CONFIG_PATH alone never
# could; make check-portaudio reads what a port really gets either way.
CHAOS_SOUND=mixer
# The plugin that moves the sound between the headset and the mixer while
# the port runs (sound.sh says how), for every port that plays through the
# system's ALSA
_follow_lib=$HERE/lib/libasound_module_pcm_chaosfollow.so
# Not for a Weston port, nor one that brings its own libasound: neither reads
# the system's bluealsa plugin, nor ChaOS's, and a headset as their default
# would leave them silent, where the mixer is built into every libasound
case "$PORT" in
--portmaster) ;;
*)
	if grep -q weston "$PORT" 2> /dev/null; then
		CHAOS_PORT_SINK= _follow_lib=
	else
		_gd=$(sed -n 's|^[[:space:]]*\(export[[:space:]]\{1,\}\)\{0,1\}GAMEDIR=.*/ports/\([^/"'"'"' ]*\).*|\2|p' "$PORT" | head -1)
		[ -n "$_gd" ] && [ -n "$(find "/roms/ports/$_gd" -maxdepth 3 -name 'libasound.so*' 2> /dev/null | head -1)" ] &&
			CHAOS_PORT_SINK= _follow_lib=
		unset _gd
	fi ;;
esac
if [ -f "$HERE/sound.sh" ] && . "$HERE/sound.sh"; then
	chaos_port_sound "$CHAOS_PORT_SINK" "${USERDATA_PATH:-$CHAOS_USERDATA}/.asoundrc" \
		/usr/share/alsa/alsa.conf /tmp "$_follow_lib"
else
	echo "ChaOS: sound through the shared mixer"
fi
# how many there are before the port starts anything (mod_ChaOS.txt)
CHAOS_EV_BASE=$(ls /dev/input/event* 2> /dev/null | wc -l)
export CHAOS_EV_BASE

# ChaOS's settings for PortMaster, put back every time: a PortMaster update
# doesn't know them. libgl_ChaOS.txt too: gl4es without GBM (it says why)
for f in mod_ChaOS.txt libgl_ChaOS.txt; do
	if [ -d "$PM" ] && [ -f "$HERE/$f" ] && ! cmp -s "$HERE/$f" "$PM/$f"; then
		cp -f "$HERE/$f" "$PM/$f"
	fi
done
# PortMaster's notes of the device (device_info_*.env), put right about 32-bit
# ports: mod_ChaOS.txt says it to what is started here, but an app that has
# just updated itself starts again by its notes, and one from before an update
# of ChaOS would have it refuse ports that run (2026-12-24)
if [ -e "${CHAOS_ARMHF_LD:-/lib/ld-linux-armhf.so.3}" ]; then
	for f in "$PM"/device_info_chaos_*.env; do
		grep -q '^DEVICE_HAS_ARMHF="N"' "$f" 2> /dev/null || continue
		sed -e 's/^DEVICE_HAS_ARMHF="N"/DEVICE_HAS_ARMHF="Y"/' \
			-e '/^DEVICE_CAPABILITIES=/{/ armhf/!s/"$/ armhf"/;}' "$f" > "$f.new" &&
			mv -f "$f.new" "$f"
	done
fi

# The input devices once the port is going, for the log: the pad, and the
# keyboard gptokeyb makes of it. And whether its sound is playing, from the
# hardware (the mixer keeps it running while anyone plays; Muse has closed
# its device before a port starts, and Diatom has gone), so a port with no
# sound says so in its log: in 2.8.0-test3 every port lost its sound and no
# log said a word (2026-11-26). At 4 s, and once more at 20 s for a port
# still loading then (Godot, .NET): two reads, nothing after.
( sleep 4; echo "inputs, 4 s in:"; grep '^N:' /proc/bus/input/devices
  # the speaker's hardware says nothing of a headset's stream, nor, where
  # the sound follows the headset, of one it has moved to (its chaos-follow:
  # lines say)
  [ "$CHAOS_SOUND" = headset ] && { echo "ChaOS: sound to the headset: whether it plays isn't read"; exit 0; }
  for t in 4 20; do
    [ $t = 20 ] && sleep 16
    st=$(head -1 /proc/asound/card0/pcm0p/sub0/status 2> /dev/null)
    [ "$st" = "state: RUNNING" ] && { echo "ChaOS: sound playing, $t s in"; break; }
    [ $t = 20 ] && [ -n "$CHAOS_SOUND_FOLLOWS" ] &&
      echo "ChaOS: no sound on the speaker, 20 s in (${st:-unknown}): the port has none, or it is on a headset (see chaos-follow)" && break
    [ $t = 20 ] && echo "ChaOS: no sound playing, 20 s in (${st:-unknown}): the port has none, or couldn't open it"
  done ) &
# stopped with the port (below), so it never reads what plays after
snd_watch=$!

# Whether the port's game has the pad open itself while gptokeyb makes keys of
# it: then a press can do two things, which Fix Double Buttons in the port's X
# menu is for (Need For Speed II SE, 2026-12-26; the maintainer asked for this
# line). Said, not judged: some ports take the sticks so on purpose. What is of
# this port is what is in its process group. Two looks, at 5 s and 21 s,
# nothing after. CHAOS_PROC is a check's stand-in.
chaos_pad_twice() {
	p=${CHAOS_PROC:-/proc}
	devs=$(awk '/^N:/ { b = /"Brick Gamepad"/ } b && /^H:/ { for (i = 1; i <= NF; i++) { sub(/.*=/, "", $i); if ($i ~ /^(js|event)[0-9]+$/) printf " %s ", $i } }' "$p/bus/input/devices" 2> /dev/null)
	[ -n "$devs" ] || return 1
	mapper= games=
	for d in $(ls -l "$p"/[0-9]*/fd 2> /dev/null | awk -v devs="$devs" '
		/:$/ { n = split($0, a, "/"); pid = a[n - 1]; next }
		/ -> \/dev\/input\// { sub(/.* -> \/dev\/input\//, ""); if (index(devs, " " $0 " ") && !seen[pid]++) print pid }'); do
		c=$(cat "$p/$d/comm" 2> /dev/null) && [ -n "$c" ] || continue
		# the group: the third field after the name, which may hold spaces
		g=$(sed 's/.*) //' "$p/$d/stat" 2> /dev/null | cut -d' ' -f3)
		[ "$g" = "$1" ] || continue
		case "$c" in gptokeyb*) mapper=1 ;; *) games="$games${games:+, }$c" ;; esac
	done
	[ -n "$mapper" ] && [ -n "$games" ] || return 1
	if [ "$CHAOS_KEYS_ONLY" = 1 ]; then
		# its SDL opens the pad to look and may leave it at that: Need For
		# Speed II SE does, and plays right (the maintainer, 2026-12-26)
		echo "ChaOS: with Fix Double Buttons on, the game has the pad open too ($games): whether it reads it isn't known"
	else
		echo "ChaOS: the game reads the pad itself ($games) as well as gptokeyb's keys: if one press does two things, turn on Fix Double Buttons in its X menu, under Button Mapping"
	fi
}
# (with a list of keys, -c: without, it is only there to quit by)
grep -q '^[^#]*GPTOKEYB.* -c' "$PORT" 2> /dev/null &&
( g=$(sed 's/.*) //' /proc/$$/stat 2> /dev/null | cut -d' ' -f3)
  sleep 5; chaos_pad_twice "$g" || { sleep 16; chaos_pad_twice "$g"; } ) &
[ "$!" = "$snd_watch" ] || snd_watch="$snd_watch $!"

# Ended from outside (ChaOS's power or Select+Start): said so, and what the
# kernel had to say (an out-of-memory kill, a crash)
trap 'echo "run.sh: stopped by ChaOS"; dmesg 2> /dev/null | tail -15; exit 143' TERM HUP INT
# The CPU's clock as it was before the port (src/main.c port_cpu_begin), put
# back as this ends, however it ends: the launcher does too, but if it is the
# one that died, the clock would stay raised until it came back. Idempotent.
cpu_back() {
	[ -f /tmp/chaos-port-cpu ] || return 0
	read -r g mn mx < /tmp/chaos-port-cpu || return 0
	c=/sys/devices/system/cpu/cpu0/cpufreq
	case "$mn$mx" in *[!0-9]*|'') return 0 ;; esac
	echo "$mn" > $c/scaling_min_freq 2> /dev/null
	echo "$mx" > $c/scaling_max_freq 2> /dev/null
	[ "$(cat $c/scaling_governor 2> /dev/null)" = "$g" ] || echo "$g" > $c/scaling_governor 2> /dev/null
}
trap cpu_back EXIT

# ChaOS's Python (tools/build-python.sh), shipped as one squashfs and
# unpacked once into userdata (the kernel can't mount it, and the card has no
# symlinks: python3 is a copy), again only when the image changes. False if
# there is none.
img="$HERE/python/chaos-python.squashfs"
py="$CHAOS_USERDATA/ports/python"
chaos_python() {
	stamp="$(wc -c < "$img" 2> /dev/null | tr -d ' ')"
	if [ -n "$stamp" ] && [ "$(cat "$py/.chaos-stamp" 2> /dev/null)" != "$stamp" ]; then
		echo "unpacking Python ($stamp bytes)"
		rm -rf "$py.new"
		"$HERE/bin/unsquashfs" -no-progress -ignore-errors -f -d "$py.new" "$img" > /dev/null 2>&1
		if [ -x "$py.new/bin/python3.11" ]; then
			[ -x "$py.new/bin/python3" ] || cp -f "$py.new/bin/python3.11" "$py.new/bin/python3"
			echo "$stamp" > "$py.new/.chaos-stamp"
			rm -rf "$py" && mv "$py.new" "$py"
		else
			echo "Python didn't unpack"
			rm -rf "$py.new"
		fi
	fi
	[ -x "$py/bin/python3" ]
}

# What is bound while a port runs (its saves, below), one mount point a line.
# Let go here too, before anything else: a port killed outright leaves them,
# and PortMaster's app would be updating a file with another over it. -l when
# a program left behind still holds one: an old port's script deletes the
# folder it is about to link, and with the saves still bound there, the saves.
card=${CHAOS_USERDATA%/.userdata/*}
export CHAOS_BINDS=/tmp/chaos-port-binds
# And all that is mounted in the home folder, whoever did it: PortMaster's own
# bind_directories leaves its there after the port, and an old port's script
# that deletes the same folder (five of the Build engine's share one) deleted
# the other's saves through it.
chaos_home_mounts() {
	h=$(cd "$HOME" 2> /dev/null && pwd -P) || return 0
	awk '{ print $2 }' /proc/mounts | sort -r | while IFS= read -r m; do
		m=$(printf '%b' "$m")
		case "$m" in "$h"/*) printf '%s\n' "$m" ;; esac
	done
}
chaos_unbind() {
	chaos_home_mounts | while IFS= read -r m; do
		/bin/umount "$m" 2> /dev/null || /bin/umount -l "$m" 2> /dev/null
	done
	[ -f "$CHAOS_BINDS" ] || return 0
	while IFS= read -r m; do
		[ -n "$m" ] && { /bin/umount "$m" 2> /dev/null || /bin/umount -l "$m" 2> /dev/null; }
	done < "$CHAOS_BINDS"
	rm -f "$CHAOS_BINDS"
}
chaos_unbind
if [ "$PORT" = --portmaster ]; then
	# ChaOS: PortMaster's own app, on ChaOS's Python. Then PortMaster's own
	# launcher, with ChaOS's hooks (chaos/launch_hooks.txt).
	chaos_python || { echo "no Python for PortMaster"; exit 1; }
	# the SDL2 ports get, under the name pySDL2 looks for first (no symlinks
	# on the card: a copy, renewed when the system's changes)
	if [ -f /usr/lib/chaos-ports/libSDL2-2.0.so.0 ]; then
		mkdir -p "$py/lib/sdl"
		cmp -s /usr/lib/chaos-ports/libSDL2-2.0.so.0 "$py/lib/sdl/libSDL2.so" ||
			cp -f /usr/lib/chaos-ports/libSDL2-2.0.so.0 "$py/lib/sdl/libSDL2.so"
	fi
	# PYTHONHOME: found by name, not by where the binary thinks it runs from
	export PATH="$py/bin:$PATH" PYTHONHOME="$py"
	mkdir -p "$PM/chaos"
	cmp -s "$HERE/chaos/launch_hooks.txt" "$PM/chaos/launch_hooks.txt" ||
		cp -f "$HERE/chaos/launch_hooks.txt" "$PM/chaos/launch_hooks.txt"
	# ChaOS's theme for it (res/ports/chaos_theme), kept up to date in
	# PortMaster/themes/, and chosen once, the first time: a theme picked in
	# PortMaster's own options afterwards is left alone
	if [ -d "$HERE/chaos_theme" ] && ! cmp -s "$HERE/chaos_theme/theme.json" "$PM/themes/chaos_theme/theme.json"; then
		rm -rf "$PM/themes/chaos_theme" && mkdir -p "$PM/themes" &&
			cp -rf "$HERE/chaos_theme" "$PM/themes/chaos_theme"
	fi
	python3 - "$PM/config/config.json" << 'PYEOF'
import json, os, sys
p = sys.argv[1]
try:
    d = json.load(open(p))
    if not isinstance(d, dict): d = {}
except Exception:
    d = {}
if "theme" not in d:
    d["theme"] = "chaos_theme"
    os.makedirs(os.path.dirname(p), exist_ok=True)
    with open(p + ".tmp", "w") as f: json.dump(d, f, indent=4)
    os.replace(p + ".tmp", p)
    print("PortMaster's theme: ChaOS")
PYEOF
	export controlfolder="$PM" PM_CUR_TTY=/dev/null
	cd "$PM" || exit 1
	/bin/bash -c 'source "$controlfolder/utils/pm_launch.txt" chaos'
	st=$?
	echo "PortMaster exited $st"
	sync
	exit $st
fi
# python3 and zip for the ports that call them - PortMaster's harbourmaster fetching a
# runtime (Dust Racing 2D), a patcher run on the first start (Lasagna Boy
# Classic's), a script - at the end of PATH, so a port's own Python (Pyxel's,
# Ren'Py's) still comes first; PYTHONHOME set for ChaOS's alone, by the
# wrapper (res/ports/pybin/python3). The Brick has neither of its own; zip is
# there whether Python is or not.
chaos_python && export CHAOS_PYTHON="$py"
export PATH="$PATH:$HERE/pybin"
# A port whose script puts /usr/lib on its library path ahead of what this
# exported (Undertale: LD_LIBRARY_PATH="/usr/lib:$GAMEDIR/lib:...") loads the
# system's SDL, which can't see the Brick's buttons with no udev - ChaOS's
# own (/usr/lib/chaos-ports) can - and the port took no button (Aquilus,
# 2.7.9-test3/4). NextUI patches such scripts; ChaOS leaves them as they
# are and preloads its SDL instead, which then stands for the system's.
# Only then, and only if the port carries no SDL of its own, and not for a
# Weston port, whose SDL is the runtime's.
if [ -f /usr/lib/chaos-ports/libSDL2-2.0.so.0 ] &&
   grep -Eq 'LD_LIBRARY_PATH=["'"'"']?[^#]*/usr/lib([:"'"'"'$]|$)' "$PORT" 2> /dev/null &&
   ! grep -q weston "$PORT" 2> /dev/null; then
	gd=$(sed -n 's|^[[:space:]]*\(export[[:space:]]\{1,\}\)\{0,1\}GAMEDIR=.*/ports/\([^/"'"'"' ]*\).*|\2|p' "$PORT" | head -1)
	if [ -z "$gd" ] || ! find "/roms/ports/$gd" -maxdepth 3 -name 'libSDL2-2.0.so*' 2> /dev/null | grep -q .; then
		export LD_PRELOAD="/usr/lib/chaos-ports/libSDL2-2.0.so.0${LD_PRELOAD:+:$LD_PRELOAD}"
		echo "ChaOS: its script puts /usr/lib first; ChaOS's SDL preloaded"
	fi
fi
# Minecraft Java Edition (1.12.2), the whole picture: what it draws through
# its off-screen buffer is lost on the Brick's graphics driver, so the title
# screen was its bottom left corner and the rest black (the maintainer, a Brick
# Pro, 2026-12-24). That setting of the game's off, its line alone changed; with
# no file yet, one with it and the version that keeps the game from "updating" it.
_mc=${CHAOS_MC_DIR:-/roms/ports/minecraftjava}/.minecraft
if grep -q '/minecraftjava' "$PORT" 2> /dev/null && [ -d "${_mc%/.minecraft}" ] &&
   ! grep -q '^fboEnable:false' "$_mc/options.txt" 2> /dev/null; then
	mkdir -p "$_mc"
	if [ ! -s "$_mc/options.txt" ]; then
		printf 'version:1343\nfboEnable:false\n' > "$_mc/options.txt.new"
	elif grep -q '^fboEnable:' "$_mc/options.txt"; then
		sed 's/^fboEnable:[a-z]*/fboEnable:false/' "$_mc/options.txt" > "$_mc/options.txt.new"
	else
		{ cat "$_mc/options.txt"; printf '\nfboEnable:false\n'; } > "$_mc/options.txt.new"
	fi && [ -s "$_mc/options.txt.new" ] && mv -f "$_mc/options.txt.new" "$_mc/options.txt" &&
		echo "ChaOS: Minecraft's off-screen buffer turned off, for the whole picture"
fi
unset _mc
# A game that takes gptokeyb's keys and opens the pad as well: every button
# did two things, and the volume keys, which are on the pad, did some too
# (Need For Speed II SE, the maintainer, 2026-12-26; its porter means it to
# have no joystick, but the program PortMaster has opens one). The pad is
# hidden from the game (mod_ChaOS.txt), and gptokeyb still has it. The
# launcher says so, by the port's Fix Double Buttons (src/portkeys.h).
if [ "$CHAOS_KEYS_ONLY" = 1 ]; then
	export CHAOS_KEYS_ONLY
	echo "ChaOS: Fix Double Buttons is on: the pad is its keys alone"
else
	unset CHAOS_KEYS_ONLY
fi
# The keys the player chose for this port (Button Mapping, src/portmap.h), for
# mod_ChaOS.txt. Copies of lists the last port left in /tmp go first
rm -f /tmp/chaos-keys.*.gptk
if [ -n "$CHAOS_KEYS_MAP" ] && [ -s "$CHAOS_KEYS_MAP" ]; then
	export CHAOS_KEYS_MAP CHAOS_KEYS_RUN="$HERE/bin/chaos-keys"
	[ -x "$CHAOS_KEYS_RUN" ] || echo "ChaOS: Button Mapping can't be done: ports/bin/chaos-keys is missing"
else
	unset CHAOS_KEYS_MAP CHAOS_KEYS_RUN
fi
# ChaOS's ALSA helper (tools/alsafix/chaos-alsafix.c): a port's sound brought
# back after the power menu froze it, which a port playing through cpal
# (Doukutsu-rs) didn't do on its own. It calls the port's own ALSA, and only
# steps in when a call fails.
if [ -f "$HERE/lib/libchaos-alsafix.so" ] && ! grep -q weston "$PORT" 2> /dev/null; then
	export LD_PRELOAD="$HERE/lib/libchaos-alsafix.so${LD_PRELOAD:+:$LD_PRELOAD}"
fi
# A port's saves in the card's common Saves folder (Saves/Ports/<its
# folder>/<folder>), as every other game's are, so the Saves that Syncthing
# shares carries them too: each folder a port keeps saves or settings in is
# bound from there over the one in the port's own folder while it runs. The
# first time, what the port had is copied there (and left where it was,
# under the bind, so nothing is lost); after, Saves' copy is the one, as
# synced from another device. Unbound as this ends (chaos_unbind), and
# again at the next start if this was cut off.
gd=$(sed -n 's|^[[:space:]]*\(export[[:space:]]\{1,\}\)\{0,1\}GAMEDIR=.*/ports/\([^/"'"'"' ]*\).*|\2|p' "$PORT" | head -1)
if [ -n "$gd" ] && [ -n "$card" ] && [ -d "/roms/ports/$gd" ] && [ -d "$card/Saves" ]; then
	for sub in saves save savedata savegames conf config cfg userdata user; do
		src="/roms/ports/$gd/$sub"
		dst="$card/Saves/Ports/$gd/$sub"
		[ -d "$src" ] || continue
		if [ ! -d "$dst" ]; then
			mkdir -p "$dst.new" && cp -a "$src/." "$dst.new/" && mv "$dst.new" "$dst" ||
				{ rm -rf "$dst.new"; echo "ChaOS: couldn't copy $sub to Saves"; continue; }
			echo "ChaOS: $gd/$sub copied to Saves/Ports"
		fi
		/bin/mount -o bind "$dst" "$src" && echo "$src" >> "$CHAOS_BINDS" &&
			echo "ChaOS: $gd/$sub kept in Saves/Ports"
	done
fi
trap 'cpu_back; chaos_unbind; kill $snd_watch 2> /dev/null' EXIT
# A port whose script doesn't read mod_ChaOS.txt (those from before 2024, and a
# few since: Grand Theft Auto Vice City, Quake 3, Counter-Strike) is given
# PortMaster's whole list of pads, 460 KB, in one variable: over the kernel's
# limit, so nothing it started could run ("Argument list too long",
# 2.9.3-test's first image, and every release before). The Brick's own lines
# stand in that list's place while it runs.
if [ -f "$PM/gamecontrollerdb.txt" ] && ! grep -q 'mod_\$' "$PORT" 2> /dev/null; then
	printf '%s\n' "$CHAOS_PAD" > /tmp/chaos-pads.txt &&
		echo "$PM/gamecontrollerdb.txt" >> "$CHAOS_BINDS" &&
		/bin/mount -o bind /tmp/chaos-pads.txt "$PM/gamecontrollerdb.txt"
fi
# Half-Life from before 2024 kept its engine beside the game; today's keeps it
# in libs.aarch64, and PortMaster's update leaves the old files, which the new
# engine finds first and can't use ("Can't initialize any renderer"). Moved
# aside, only where the new ones are there too.
hl=/roms/ports/Half-Life
if [ -f "$hl/libs.aarch64/libxash.so" ] && [ -f "$hl/libxash.so" ] && grep -q 'xash3d\.\$' "$PORT" 2> /dev/null; then
	mkdir -p "$hl/old-files"
	for f in filesystem_stdio libmenu libref_gl libref_gles2 libref_soft libxash; do
		[ -f "$hl/libs.aarch64/$f.so" ] && [ -f "$hl/$f.so" ] && mv "$hl/$f.so" "$hl/old-files/"
	done
	echo "ChaOS: an older Half-Life's files moved to Half-Life/old-files"
fi
# An old port's script deletes its folder in the home folder and links the
# port's own there, at every start. The card holds no links, so the game saved
# into a plain folder that the next start deleted (AM2R, Undertale, Quake 3).
# bin/ln binds it instead. What the last session left there is moved aside the
# first time, not deleted: ports/home-kept.
if [ -n "$(chaos_home_mounts)" ]; then
	echo "ChaOS: something is still mounted in the ports' home folder, and this script may delete it: not started"
	exit 1
fi
game=$(sed -n 's/^[[:space:]]*GAME="\{0,1\}\([A-Za-z0-9._-]*\)"\{0,1\}[[:space:]]*$/\1/p' "$PORT" 2> /dev/null | head -1)
grep -oE 'rm -rf? +"?(~|\$HOME|\$\{HOME\})/[^";&|]+' "$PORT" 2> /dev/null | while IFS= read -r l; do
	d=$(printf '%s' "$l" | sed 's|^rm -rf* *"*[^/]*/||; s|\\ | |g; s|[ /]*$||')
	# Descent's: ~/.$GAME
	[ -n "$game" ] && d=$(printf '%s' "$d" | sed "s|\${GAME}|$game|g; s|\$GAME|$game|g")
	case "/$d/" in *'$'*|*'*'*|*/../*|*/./*|//) continue ;; esac
	[ -d "$HOME/$d" ] && [ -n "$(ls -A "$HOME/$d" 2> /dev/null)" ] || continue
	grep -qE 'ln +-[a-zA-Z]*s.*(~|HOME)' "$PORT" || continue
	# the five newest of this one: where nothing can be linked it is still
	# deleted, and so moved, at every start
	ls -d "$CHAOS_USERDATA"/ports/home-kept/2*/"$d" 2> /dev/null | sort -r | tail -n +5 |
		while IFS= read -r o; do rm -rf "$o"; done
	k="$CHAOS_USERDATA/ports/home-kept/$(date +%Y%m%d-%H%M%S)/$d"
	mkdir -p "$(dirname "$k")" && mv "$HOME/$d" "$k" &&
		echo "ChaOS: what the last session left in $d kept in ports/home-kept"
done
cd "$(dirname "$PORT")" || exit 1
/bin/bash "$PORT"
st=$?
echo "port exited $st"
# a crash or the kernel's out-of-memory killer leaves its mark here
dmesg 2> /dev/null | grep -iE "killed process|out of memory|segfault|unhandled|oom" | tail -10
sync
exit $st
