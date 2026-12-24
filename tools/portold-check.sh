#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# ChaOS: make check-portold. Old ports' scripts, which don't read
# mod_ChaOS.txt and link their saves into the home folder, through the real
# run.sh on a card that holds no links.
#
# What broke (2.9.3-test's first image and every release before, 2026-12-24):
# - Quake 3 and Grand Theft Auto Vice City didn't start, "Argument list too
#   long": PortMaster's whole pad list in one variable
# - AM2R, Undertale, Need For Speed II SE: the link refused, the game's saves
#   in a plain folder that the script deleted at the next start
ROOT=$(cd "$(dirname "$0")/.." && pwd)
if [ -z "$PORTOLD_IN" ]; then
	export PORTOLD_IN=1
	if [ "$(id -u)" = 0 ] && unshare -m true 2> /dev/null; then exec unshare -m bash "$0"
	elif sudo -n unshare -m true 2> /dev/null; then exec sudo -n PORTOLD_IN=1 unshare -m bash "$0"
	elif unshare -rm true 2> /dev/null; then exec unshare -rm bash "$0"; fi
	echo "portold: skipped (nothing can be mounted here)"; exit 0
fi
mount --make-rprivate / 2> /dev/null
W=$(mktemp -d /tmp/portold.XXXXXX)
trap 'rm -f /tmp/chaos-port-binds; rm -rf "$W"' EXIT
fails=0
bad() { echo "portold: $*"; [ -f "$W/log" ] && sed 's/^/    /' "$W/log"; fails=1; }
card=$W/card; ud=$card/.userdata/brick; pm=$card/roms/ports/PortMaster; gd=$card/roms/ports/am2r
mkdir -p "$W/ChaOS" "$ud/ports" "$card/Saves" "$pm" "$gd/conf/am2r"
cp -r "$ROOT/res/ports" "$W/ChaOS/ports"
rm -f "$W/ChaOS/ports/sound.sh" "$W/ChaOS/ports/bin/"{pgrep,pkill,tar,mount}
sed -i "s|/roms/ports|$card/roms/ports|g; s|/tmp/chaos-port-binds|$W/binds|g; s|( sleep 4; echo|( exit 0; echo|" "$W/ChaOS/ports/run.sh"
# the card's ln: no links
printf '#!/bin/sh\necho "ln: $*: Operation not permitted" >&2\nexit 1\n' > "$W/noln"; chmod +x "$W/noln"
export CHAOS_REAL_LN="$W/noln"
# as long as PortMaster's, and its own get_controls (control.txt)
yes '03000000000000000000000000000000,A pad,a:b0,b:b1,platform:Linux,' | head -c 472286 > "$pm/gamecontrollerdb.txt"
db=$(cksum < "$pm/gamecontrollerdb.txt")
cat > "$pm/control.txt" << EOF
get_controls() {
  export SDL_GAMECONTROLLERCONFIG_FILE="$W/gamecontrollerdb.txt"
  cp "$pm/gamecontrollerdb.txt" "$W/gamecontrollerdb.txt"
  sdl_controllerconfig="\$(< "\${SDL_GAMECONTROLLERCONFIG_FILE}")"
}
EOF
echo original > "$gd/conf/am2r/config.ini"
port() {
	cat > "$card/roms/ports/AM2R.sh" << EOF
#!/bin/bash
source $pm/control.txt
get_controls
GAMEDIR="$card/roms/ports/am2r"
\$ESUDO rm -rf ~/.config/am2r
$1
export SDL_GAMECONTROLLERCONFIG="\$sdl_controllerconfig"
/bin/echo "it ran: \$(printenv SDL_GAMECONTROLLERCONFIG | grep -c 'Brick Gamepad')"
echo "it had: \$(cat ~/.config/am2r/config.ini 2> /dev/null)"
echo "$2" > ~/.config/am2r/config.ini
$3
EOF
	CHAOS_USERDATA="$ud" sh "$W/ChaOS/ports/run.sh" "$card/roms/ports/AM2R.sh" < /dev/null > /dev/null 2>&1
	sleep 0.3; cp "$ud/ports/last.log" "$W/log" 2> /dev/null
}
said() { grep -qF "$1" "$W/log"; }
saves=$card/Saves/Ports/am2r/conf/am2r/config.ini
link='ln -sfv $GAMEDIR/conf/am2r/ ~/.config/'
mkdir -p "$ud/ports/home/.config/am2r"; echo last > "$ud/ports/home/.config/am2r/config.ini"
port "$link" first
said "it ran: 2" || bad "a script without mod_ChaOS.txt: nothing it starts runs, or not with the Brick's pad"
said "it had: original" || bad "the port's own saves aren't what it was given"
[ "$(cat "$saves")" = first ] || bad "what it saved isn't in Saves/Ports: $(cat "$saves")"
[ "$(cat "$ud"/ports/home-kept/*/.config/am2r/config.ini 2> /dev/null)" = last ] || bad "the last session's, left in the home folder: not kept"
[ -z "$(ls -A "$ud/ports/home/.config/am2r")" ] || bad "still bound after it ended"
[ "$(cksum < "$pm/gamecontrollerdb.txt")" = "$db" ] || bad "PortMaster's pad list isn't as it was"
port "$link" second
said "it had: first" || bad "the next start hasn't what was saved"
# killed outright, everything still bound: the script's rm must not find them
port "$link" third 'touch '"$W/now"'; kill -9 $PPID; exit'
[ -s "$W/binds" ] || bad "the check: nothing was left bound"
port "$link" fourth
said "it had: third" || bad "after one killed outright: its saves deleted"
# a port left holding its folder, as the next starts
port "$link" fifth 'cd ~/.config/am2r && (sleep 8 &) ; kill -9 $PPID; exit'
port "$link" sixth
said "it had: fifth" || bad "with a program left in the folder: its saves deleted"
# into a name of its own, and with a space
port 'mkdir -p ~/.config; ln -s "$GAMEDIR/conf/am2r" ~/.config/am2r' seventh
said "it had: sixth" || bad "a link given its own name"
# PortMaster's app next, with a port's leftovers: its files must be its own
port "$link" eighth 'kill -9 $PPID; exit'
CHAOS_USERDATA="$ud" sh "$W/ChaOS/ports/run.sh" --portmaster < /dev/null > /dev/null 2>&1
[ "$(cksum < "$pm/gamecontrollerdb.txt")" = "$db" ] || bad "PortMaster's app started with ChaOS's list over its own"
# another port's saves, bound by PortMaster's bind_directories and left there,
# in the folder this one's script deletes (Duke Nukem 3D, Redneck Rampage)
mkdir -p "$card/roms/ports/duke/savedata" "$ud/ports/home/.config/am2r"
echo duke > "$card/roms/ports/duke/savedata/save"
mount --bind "$card/roms/ports/duke/savedata" "$ud/ports/home/.config/am2r"
port "$link" ninth
[ "$(cat "$card/roms/ports/duke/savedata/save" 2> /dev/null)" = duke ] || bad "another port's saves deleted through what PortMaster left bound"
said "it had: eighth" || bad "with another port's left bound: not its own saves"
# the whole game folder linked, its saves with it, as in Saves/Ports
port 'ln -s "$GAMEDIR" ~/.local/share/; echo whole > ~/.local/share/am2r/conf/am2r/config.ini; mkdir -p ~/.config/am2r' tenth
[ "$(cat "$saves")" = whole ] || bad "the whole folder linked: its saves aren't Saves/Ports's"
# what is kept: five of each, and never another's; ~/.$GAME read as Descent's
H=$ud/ports/home; K=$ud/ports/home-kept
mkdir -p "$K/20260101-000000/.other"; echo other > "$K/20260101-000000/.other/s"
for i in 1 2 3 4 5 6 7; do mkdir -p "$K/2026020$i-000000/.d2x"; echo $i > "$K/2026020$i-000000/.d2x/s"; done
mkdir -p "$H/.d2x"; echo now > "$H/.d2x/s"
printf '#!/bin/bash\nGAME="d2x"\nGAMEDIR="%s"\nrm -rf ~/.$GAME\nln -sfv $GAMEDIR/conf/.$GAME ~/\n: mod_$\n' "$card/roms/ports/descent2" > "$card/roms/ports/Descent 2.sh"
CHAOS_USERDATA="$ud" sh "$W/ChaOS/ports/run.sh" "$card/roms/ports/Descent 2.sh" < /dev/null > /dev/null 2>&1
[ -f "$K/20260101-000000/.other/s" ] || bad "another port's kept saves pruned"
[ "$(cat "$K"/2*/.d2x/s | tr '\n' ' ')" = "4 5 6 7 now " ] || bad "kept of Descent 2: $(cat "$K"/2*/.d2x/s | tr '\n' ' ')"
# Half-Life's 2023 engine beside today's, which loaded it and stopped
hl=$card/roms/ports/Half-Life; n="filesystem_stdio libmenu libref_gl libref_gles2 libref_soft libxash"
mkdir -p "$hl/libs.aarch64"; for f in $n; do echo old > "$hl/$f.so"; done
halflife() {
	printf '#!/bin/bash\n: mod_$ ./xash3d.${DEVICE_ARCH}\n' > "$card/roms/ports/Half-Life.sh"
	CHAOS_USERDATA="$ud" sh "$W/ChaOS/ports/run.sh" "$card/roms/ports/Half-Life.sh" < /dev/null > /dev/null 2>&1
}
halflife; [ -f "$hl/libxash.so" ] || bad "an old Half-Life, not updated: its engine moved"
for f in $n; do echo new > "$hl/libs.aarch64/$f.so"; done
halflife
for f in $n; do
	[ ! -e "$hl/$f.so" ] && [ "$(cat "$hl/old-files/$f.so" 2> /dev/null)" = old ] && [ "$(cat "$hl/libs.aarch64/$f.so")" = new ] ||
		bad "Half-Life: the old $f.so not moved aside"
done
# elsewhere it fails as ln does
(HOME=$W/h CHAOS_BINDS=$W/binds sh "$W/ChaOS/ports/bin/ln" -s "$gd" "$W/other") 2> /dev/null && bad "a link outside the home folder: said to be made"
[ $fails = 0 ] || exit 1
echo "portold: ok"
