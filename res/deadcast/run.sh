#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
#
# ChaOS: a Dreamcast game, in Deadcast (dist/brick/deadcast), started by the
# launcher as a port is: a process group of its own, ended on power or
# Select+Start held. The GPU's driver with Vulkan is in by then (gpu.sh).
#
#   run.sh <game>     a .chd, .gdi or .cdi, or an .m3u naming one
#
# CHAOS_USERDATA, CHAOS_CARD, CHAOS_ROOT and CHAOS_STICKS come from the launcher. What
# Deadcast prints goes to <userdata>/deadcast/last.log.
HERE=$(cd "$(dirname "$0")" && pwd)
CARD=${CHAOS_CARD:-/mnt/SDCARD}
ROOT=${CHAOS_ROOT:-$CARD/ChaOS}
export DEADCAST_HOME="$CHAOS_USERDATA/deadcast"
export HOME="$DEADCAST_HOME"
SAVES="$CARD/Saves/Dreamcast"
mkdir -p "$DEADCAST_HOME/mappings" "$SAVES"

exec > "$DEADCAST_HOME/last.log" 2>&1
echo "ChaOS $(cat "$ROOT/CHAOS" 2>/dev/null): Dreamcast"
date

ROM=$1
DISC=$ROM
case "$ROM" in
*.[mM]3[uU])
	# the first disc it names, beside it unless the path is whole; the others
	# are found by Deadcast in the same folder (Options > Console > Change Disc)
	# (the byte order mark by its bytes, which the Brick's sed must be given)
	BOM=$(printf '\357\273\277')
	DISC=$(tr -d '\r' < "$ROM" | sed -e "1s/^$BOM//" -e '/^[[:space:]]*$/d' -e '/^#/d' | head -n 1)
	case "$DISC" in /*) ;; *) DISC="$(dirname "$ROM")/$DISC" ;; esac
	;;
esac
[ -f "$DISC" ] || { echo "run.sh: the playlist's first disc isn't there"; exit 3; }

# The settings, ChaOS's to begin with; the player's kept after. The two folders
# are ChaOS's whatever the file says: VMUs and states are saves
CFG="$DEADCAST_HOME/emu.cfg"
[ -s "$CFG" ] || cp "$HERE/emu.cfg" "$CFG"
setcfg() {
	awk -v k="$1" -v v="$2" '
		/^\[/ { if (on && !did) { print k " = " v; did = 1 } on = ($0 ~ /^\[config\]/) }
		on && index($0, k " =") == 1 { if (!did) print k " = " v; did = 1; next }
		{ print }
		END { if (!did) { if (!on) print "[config]"; print k " = " v } }' "$CFG" > "$CFG.new" &&
		[ -s "$CFG.new" ] && mv "$CFG.new" "$CFG"
}
setcfg Dreamcast.VMUPath "$SAVES"
setcfg Dreamcast.SavestatePath "$SAVES"

export DEADCAST_CHAOS=1 PLATFORM=tg5040
export DEADCAST_ROM="$ROM"
export DEADCAST_BIOS_PATH="$CARD/Bios:$CARD/Bios/DC"
# no window: it draws to the screen itself. SDL reads the pad and plays the sound
export SDL_VIDEODRIVER=dummy
M="a:b0,b:b1,x:b2,y:b3,leftshoulder:b4,rightshoulder:b5,back:b8,start:b9,guide:b10,platform:Linux,"
export SDL_GAMECONTROLLERCONFIG="19001eec427269636b2047616d657000,Brick Gamepad,$M
19000000427269636b2047616d657000,Brick Gamepad,$M"
# the Vulkan driver's libraries, ahead of the system's of the same names, for
# this program alone; and the SDL ports use, which finds the pad with no udev
export LD_LIBRARY_PATH="/usr/lib/chaos-gpu:/usr/lib/chaos-ports"

# Its sound where a port's goes (ports/sound.sh)
if [ -f "$ROOT/ports/sound.sh" ] && . "$ROOT/ports/sound.sh"; then
	chaos_port_sound "$CHAOS_PORT_SINK" "$CHAOS_USERDATA/.asoundrc" /usr/share/alsa/alsa.conf /tmp \
		"$ROOT/ports/lib/libasound_module_pcm_chaosfollow.so"
fi

# The kernel's messages off the serial console while it plays: they hold up the
# screen's flip (Deadcast's own launch.sh)
LEVEL=$(cut -f1 /proc/sys/kernel/printk)
quiet() { echo "$1" > /proc/sys/kernel/printk; } 2> /dev/null
# Deadcast lets the speaker's amplifier go sooner while a game loads in silence
# (core/audio/audiostream.cpp); as it was, however it ends
AMP=/sys/module/sun50iw10_codec/parameters/amp_hold_ms
HOLD=$(cat "$AMP" 2> /dev/null)
amp() { [ -z "$HOLD" ] || echo "$HOLD" > "$AMP"; } 2> /dev/null
trap 'quiet "$LEVEL"; amp; echo "run.sh: stopped by ChaOS"; exit 143' TERM HUP INT
quiet 1
cd "$HERE" || exit 1
# On a test image alone, a newer Deadcast put on the card is taken: a fix to try
# without a whole image
EXE=./deadcast
if [ -f "$ROOT/TESTIMAGE" ] && [ -s "$DEADCAST_HOME/deadcast" ]; then
	EXE="$DEADCAST_HOME/deadcast"
	echo "ChaOS: the card's own Deadcast, to try"
fi
"$EXE" "$DISC"
st=$?
quiet "$LEVEL"
amp
echo "the speaker's amplifier: $(cat "${AMP%/*}/amp_stats" 2> /dev/null | tr '\n' ' ')"
echo "deadcast exited $st"
dmesg 2> /dev/null | grep -iE "killed process|out of memory|segfault|unhandled|oom|PVR" | tail -20
sync
exit $st
