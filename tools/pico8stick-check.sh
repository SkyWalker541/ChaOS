#!/bin/sh
# ChaOS: make check-pico8stick. The Brick Pro's left stick moves PICO-8's
# d-pad (res/pico8/run.sh), through the SDL PICO-8 loads, under qemu-user
# (tools/pico8stick-check.c says what broke).
#
# run.sh itself runs, in sh and in busybox ash (the Brick's shell), with a
# stand-in pico8_64 that writes down the SDL_GAMECONTROLLERCONFIG it was
# given; that mapping goes to the ports' own SDL (dist/brick/portlibs.tar.xz,
# 2.32), on a virtual pad.
#
#   tools/pico8stick-check.sh BUILD_DIR
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
B=$1
[ -n "$B" ] || { echo "usage: tools/pico8stick-check.sh BUILD_DIR" >&2; exit 2; }
LIBC=/usr/aarch64-linux-gnu
fail() { echo "pico8stick-check: $*" >&2; exit 1; }

for t in aarch64-linux-gnu-gcc qemu-aarch64 busybox; do
	command -v $t > /dev/null 2>&1 ||
		fail "needs $t (apt install gcc-aarch64-linux-gnu qemu-user busybox): no check is skipped"
done
[ -x "$LIBC/lib/ld-linux-aarch64.so.1" ] || fail "needs arm64 glibc in $LIBC (gcc-aarch64-linux-gnu)"

rm -rf "$B"
mkdir -p "$B/sys" "$B/lib"
tar xJf "$ROOT/dist/brick/portlibs.tar.xz" -C "$B" \
	usr/lib/chaos-ports/libSDL2-2.0.so.0 usr/lib/chaos-ports/libSDL2-2.0.so.0.3200.10
cp "$B/usr/lib/chaos-ports/libSDL2-2.0.so.0.3200.10" "$B/lib/libSDL2-2.0.so.0"
tar xJf "$ROOT/tools/fixtures/brick-sysroot/sysroot.tar.xz" -C "$B/sys" ./include/SDL2
aarch64-linux-gnu-gcc -std=gnu11 -O1 -Wall -Wextra -Werror -I"$B/sys/include" -D_REENTRANT \
	-o "$B/pico8stick-check" "$ROOT/tools/pico8stick-check.c" "$B/lib/libSDL2-2.0.so.0"

# run.sh as the card has it, with PICO-8 a stand-in
mkdir -p "$B/card/TortOS/pico8" "$B/card/PICO-8" "$B/ud"
cp "$ROOT/res/pico8/run.sh" "$B/card/TortOS/pico8/run.sh"
cat > "$B/card/PICO-8/pico8_64" <<'EOF'
#!/bin/sh
printf '%s\n' "$SDL_GAMECONTROLLERCONFIG" > "$CHAOS_USERDATA/pad"
EOF
chmod +x "$B/card/PICO-8/pico8_64"

# the mapping run.sh gives PICO-8, from its first comma past the name
pad() {   # SHELL STICKS
	rm -f "$B/ud/pad"
	CHAOS_STICKS=$2 CHAOS_CARD="$B/card" CHAOS_USERDATA="$B/ud" TMPDIR="$B" \
		$1 "$B/card/TortOS/pico8/run.sh" "$B/card/Roms/PICO-8/a.p8" ||
		fail "run.sh ($1) didn't run PICO-8: $(cat "$B/ud/pico-8/last.log" 2>/dev/null)"
	[ -s "$B/ud/pad" ] || fail "run.sh ($1) gave PICO-8 no pad"
	head -n 1 "$B/ud/pad" | cut -d, -f3-
}
sdl() {
	qemu-aarch64 -L "$LIBC" -E LD_LIBRARY_PATH="$B/lib" -E SDL_JOYSTICK_HIDAPI=0 \
		"$B/pico8stick-check" "$@"
}

for sh in sh "busybox ash"; do
	# the Brick Pro's, as Calibrate Sticks has a Pro's: every axis reversed,
	# the right stick on a3 and a4
	m=$(pad "$sh" "leftx:a0~,lefty:a1~,rightx:a3~,righty:a4~,")
	grep -q "sticks: the left stick as the d-pad" "$B/ud/pico-8/last.log" ||
		fail "run.sh ($sh) didn't say the stick is the d-pad"
	sdl "$m" - - sticks
	# one running the usual way
	sdl "$(pad "$sh" "leftx:a0,lefty:a1,")" + + sticks
	# a Brick: no sticks, and nothing said
	m=$(pad "$sh" "")
	! grep -q "sticks:" "$B/ud/pico-8/last.log" || fail "run.sh ($sh) said a stick on a Brick"
	sdl "$m" + + none
	# what the launcher would never send is left out, not passed to SDL
	m=$(pad "$sh" "leftx:a0~,lefty:b3,leftx:x,")
	[ "$m" = "$(pad "$sh" "")" ] && fail "run.sh ($sh) dropped the good field with the bad"
	[ "$m" = "$(pad "$sh" "" | sed 's/platform:Linux,$/dpright:-a0,dpleft:+a0,platform:Linux,/')" ] ||
		fail "run.sh ($sh) passed a bad stick field to SDL: $m"
done
echo "ok: the Brick Pro's left stick is PICO-8's d-pad (run.sh in sh and ash, SDL 2.32)"

# START and SELECT are its pause menu, and MENU (b10) nobody's but ChaOS's: with
# it PICO-8's too, MENU + X took a picture of the pause menu (2026-12-26)
M=$(sed -n 's/^M="//p' res/pico8/run.sh)
case "$M" in *b10*) echo "FAIL: MENU is still PICO-8's: $M"; exit 1 ;; esac
case "$M" in *start:b9,start:b8,*) echo "ok: START and SELECT pause PICO-8, MENU is ChaOS's" ;;
*) echo "FAIL: PICO-8's pause menu isn't on START and SELECT: $M"; exit 1 ;; esac
