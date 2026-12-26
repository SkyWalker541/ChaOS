#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# ChaOS: make check-portmap, its second half: a port started as run.sh and
# mod_ChaOS.txt start it, with keys changed in Button Mapping. The mapper gets
# a copy of the port's list with them in; and nothing in PortMaster's folder
# or the port's is any different after (the maintainer, 2026-12-26: "make sure
# that none of the ports work will mess up portmaster ... and its own updates")
ROOT=$(cd "$(dirname "$0")/.." && pwd)
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
bad=0
ck() { if [ "$1" = "$2" ]; then echo "ok   $3"; else echo "FAIL $3: got [$1], not [$2]"; bad=1; fi; }
P=$T/PortMaster G="$T/ports/my game"; mkdir -p "$P" "$G" "$T/bin"
# the mapper: says its words, and the list it was given
for m in gptokeyb gptokeyb2; do
	printf '#!/bin/sh\necho "$0" | sed "s#.*/##"; for w in "$@"; do [ "$c" ] && { cp "$w" "%s/given"; echo "list $w"; } || echo "word $w"; c=; [ "$w" = -c ] && c=1; done\nexit 0\n' "$T" > "$P/$m"; chmod +x "$P/$m"
done
printf 'a = up\nb = down\nb = repeat\nl1 = z\nleft_analog_up = mouse_movement_up\nleft_analog_down = mouse_movement_down\nup = up\nmouse_scale = 512' > "$G/old.gptk"
printf '[config]\nmouse_scale = 512\n[controls]\na = "up" repeat\nleft_analog = mouse_movement\n[controls:hotkey]\na = q\n' > "$G/new.ini"
cp "$ROOT/res/ports/mod_ChaOS.txt" "$P/"
sum() { (cd "$T" && find PortMaster ports -type f -exec cksum {} + | sort); }
# start NAME LIST KEYS LAYOUT: the lines of run.sh and mod_ChaOS.txt that make
# the mapper's word, then the port's own line
sed -n '/^# The keys the player chose for this port (Button Mapping/,/^fi$/p' "$ROOT/res/ports/run.sh" | sed "s#/tmp/chaos-keys#$T/chaos-keys#" > "$T/run"
grep -q 'export CHAOS_KEYS_MAP' "$T/run" || { echo "FAIL run.sh's lines weren't found"; exit 1; }
sed -n '/^# The keys the player chose for this port/,/^fi$/p' "$P/mod_ChaOS.txt" > "$T/mod"
start() {
	rm -f "$T/given" "$T/map"
	[ -z "$3" ] || "$ROOT/build-native/portmap-check" "$3" "$4" > "$T/map"
	(cd "$G" && HERE="$ROOT/res/ports" CHAOS_KEYS_TMP="$T" CHAOS_KEYS_MAP="${3:+$T/map}" T="$T" N="$1" L="$2" P="$P" bash -c '
		. "$T/run"; export CHAOS_KEYS_TMP
		GPTOKEYB=" $P/gptokeyb -1" GPTOKEYB2=" env A=1 $P/gptokeyb2 -1"
		. "$T/mod"
		if [ "$N" = 2 ]; then $GPTOKEYB2 "my game" -c "$L" textinput; else $GPTOKEYB "my game" -c "$L" textinput; fi')
}
# the Brick's shell and awk are BusyBox's: all of it again with those
if [ -z "$AGAIN" ] && command -v busybox > /dev/null; then
	mkdir "$T/bb"; for a in sh awk sed grep tail; do ln -s "$(command -v busybox)" "$T/bb/$a"; done
	AGAIN=1 PATH="$T/bb:$PATH" sh "$0" | sed 's/$/ (BusyBox)/' > "$T/bbout"; cat "$T/bbout"; grep -q FAIL "$T/bbout" && bad=1
fi
was=$(sum)
ck "$(start 1 ./old.gptk "" xbox | tr '\n' ',')" "gptokeyb,word -1,word my game,word -c,list ./old.gptk,word textinput," "nothing changed: the mapper just as PortMaster starts it"
out=$(start 1 ./old.gptk "A:enter L1:none LU:w" xbox | grep -v '^ChaOS:' | sed "s#$T/chaos-keys\.[0-9]*\.gptk#COPY#" | tr '\n' ',')
ck "$out" "gptokeyb,word -1,word my game,word -c,list COPY,word textinput," "changed: the same words, a copy of the list"
ck "$(grep -v '^nokey' "$T/given" | grep -v "end$" | tr '\n' ',')" "a = up,up = up,mouse_scale = 512,b = enter,b = repeat,l1 = clear,left_analog_up = w," "the Brick's A is the mapper's b, and the rest as they were"
start 1 "$G/old.gptk" "A:enter" nintendo > /dev/null; ck "$(grep -c '^a = enter' "$T/given")$(grep -c '^b = down' "$T/given")" 11 "Nintendo: its a"
start 1 ./old.gptk "DU:mouse DD:mouse DL:mouse DR:mouse" xbox > /dev/null; ck "$(tail -n 2 "$T/given" | head -n 1)" "up = mouse_movement_up" "the pointer on the d-pad"
start 2 ./new.ini "B:; LU:up LD:down LL:left LR:right" xbox > /dev/null
ck "$(tr '\n' ',' < "$T/given")" '[config],mouse_scale = 512,[controls],a = ";" repeat,left_analog_up = "up",left_analog_down = "down",left_analog_left = "left",left_analog_right = "right",[controls:hotkey],a = q,# chaos-keys end,' "gptokeyb2: in its [controls], the others left"
ck "$(start 1 ./none.gptk "A:enter" xbox 2>/dev/null | grep '^list')" "list ./none.gptk" "a list that isn't there: started as before"
# no room in /tmp for the copy: the port's own list, not half of one
mkdir "$T/full"; if mount -t tmpfs -o size=4k none "$T/full" 2> /dev/null; then
	cp "$G/old.gptk" "$T/long"; i=0; while [ $i -lt 600 ]; do echo "# a line to fill it"; i=$((i + 1)); done >> "$T/long"
	"$ROOT/build-native/portmap-check" "A:enter" xbox > "$T/map"
	ck "$(CHAOS_KEYS_TMP="$T/full" CHAOS_KEYS_MAP="$T/map" sh "$ROOT/res/ports/bin/chaos-keys" "$P/gptokeyb" -1 x -c "$T/long" | grep '^list')" "list $T/long" "no room for the copy: its own list"
	umount "$T/full"
fi
ck "$(sum)" "$was" "nothing in PortMaster's folder or the port's changed"
# every helper of a port's is put on the card: the image names them one by one,
# and test image 12 was first built without this one (2026-12-26)
for f in "$ROOT"/res/ports/bin/*; do
	grep -q "res/ports/bin/${f##*/}\"" "$ROOT/tools/chaos-image.sh" || { echo "FAIL ports/bin/${f##*/} isn't in the image"; bad=1; }
done
# PortMaster's own app never takes them
ck "$(grep -c 'gui ? NULL : port_map_env' "$ROOT/src/main.c")" 1 "never for PortMaster's own app"
exit $bad
