#!/bin/sh
# make check-testimage: a ChaOS test image's boot rule (tools/testimage-rule.sh)
# run in the boot's own start() (tools/fixtures/init.d-tortos: a ChaOS
# release's /etc/init.d/tortos, 2.8.13-test's, SEED_V emptied) against a
# card in each state. What broke (2026-12-11): test images were numbered
# past the release they led to (2.8.18-test while 2.8.13-test was made), so
# the maintainer's card was ahead of the real draft and refused it. Now a
# test image keeps its release's version, seeds one below it, and its boot
# takes its files over any other build; a release over a test image takes
# by its number, as ever.
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
FIX=$ROOT/tools/fixtures/init.d-tortos
W=$(mktemp -d)
trap 'rm -rf "$W"' EXIT
fail=0

# An image's init: a release's (as is) or a test image's (the rule put in),
# seeding $2 (three numbers), its card and seed in $W
mkinit() { # KIND SEEDV
	sed -e "s|^CARD=.*|CARD=$W/card|" -e "s|^SEED=.*|SEED=$W/seed|" -e "s|^PID=.*|PID=$W/pid|" \
	    -e "s|> /dev/kmsg|>> $W/kmsg|g" "$FIX" > "$W/init.$1"
	IFS=. read -r a b c <<V
$2
V
	sed -i "s/^SEED_V=.*/SEED_V=$((a * 1000000 + b * 1000 + c))/" "$W/init.$1"
	[ "$1" = release ] || sh "$ROOT/tools/testimage-rule.sh" "$W/init.$1"
}
mkseed() { # NAME SEEDV [TESTID]
	rm -rf "$W/seed"; mkdir -p "$W/seed/ChaOS"
	echo "$2" > "$W/seed/ChaOS/VERSION"; echo "$1" > "$W/seed/ChaOS/CHAOS"
	echo "build $1 $3" > "$W/seed/ChaOS/tortos.elf"
	printf 'exit 0\n' > "$W/seed/ChaOS/launch.sh"
	[ -z "$3" ] || echo "$1 test image $3" > "$W/seed/ChaOS/TESTIMAGE"
}
boot() { # KIND: runs the image's start(); the card's build after it
	: > "$W/kmsg"
	(cd "$W" && ${BOOT_SH:-sh} "$W/init.$1" start) || true
	sleep 0.1
	cat "$W/card/ChaOS/tortos.elf"
}
ck() { # WHAT GOT WANT
	if [ "$2" = "$3" ]; then echo "ok:   $1"; else echo "FAIL: $1: the card has \"$2\", wanted \"$3\""; fail=1; fi
}
card_from() { # put the seed on a fresh card, as a first boot does
	rm -rf "$W/card"; mkdir -p "$W/card"; boot "$1" > /dev/null
}

# A card on the release 2.8.13-test (seeds 2.8.12); test image 1 of
# 2.8.14-test (a release would seed 2.8.13; a test image 2.8.12)
mkinit release 2.8.12; mkseed 2.8.13-test 2.8.12; card_from release
mkinit test 2.8.12;    mkseed 2.8.14-test 2.8.12 one
ck "a test image over a release at the same number" "$(boot test)" "build 2.8.14-test one"
ck "the card's number is the test image's (one below its release)" "$(cat "$W/card/ChaOS/VERSION")" "2.8.12"
ck "the same test image again: not copied" "$(boot test > /dev/null; grep -c 'copying it' "$W/kmsg" || true)" "0"
mkseed 2.8.14-test 2.8.12 two
ck "the next test image of the same version" "$(boot test)" "build 2.8.14-test two"
mkinit release 2.8.13; mkseed 2.8.14-test 2.8.13
ck "the real 2.8.14-test over its test image" "$(boot release)" "build 2.8.14-test "
mkinit release 2.8.13
ck "the real one again: not copied" "$(boot release; grep -c 'copying it' "$W/kmsg" || true)" "build 2.8.14-test 
0"
# The same test image put back after its release: the release left the
# old TESTIMAGE on the card (seed only adds), but the number is the
# release's, so it is taken (the separate review, 2026-12-11)
mkinit test 2.8.12; mkseed 2.8.14-test 2.8.12 two
ck "the same test image put back after its release" "$(boot test)" "build 2.8.14-test two"
ck "and not again at the next boot" "$(boot test > /dev/null; grep -c 'copying it' "$W/kmsg" || true)" "0"
# The maintainer's case: a card left on a higher test number (2.8.18-test,
# seeding 2.8.17) by the old way
mkinit release 2.8.17; mkseed 2.8.18-test 2.8.17; card_from release
mkinit test 2.8.12;    mkseed 2.8.14-test 2.8.12 three
ck "a test image over a card numbered far above it" "$(boot test)" "build 2.8.14-test three"
mkinit release 2.8.13; mkseed 2.8.14-test 2.8.13
ck "and the real release over that" "$(boot release)" "build 2.8.14-test "
# The player's own files, over every kind of update: byte for byte, none gone
# (the maintainer, 2026-12-31: his Saves, States, Favorites and Recently Played
# looked lost after one; this is where the image itself is ruled out)
player() { (cd "$W/card" && find Saves .userdata Bios Roms Music -type f -exec md5sum {} + | sort -k2); }
mkdir -p "$W/card/Saves/States/NES" "$W/card/.userdata/shared/.tortos" "$W/card/.userdata/brick" "$W/card/Bios" "$W/card/Roms/NES" "$W/card/Music"
for f in "Saves/A Game.srm" "Saves/States/NES/A Game.1.state" "Saves/States/NES/A Game.auto.state" .userdata/shared/.tortos/library.db \
         .userdata/shared/.tortos/library.db-wal .userdata/brick/tortos.db Bios/a.bin "Roms/NES/A Game.nes" Music/a.mp3; do echo "the player's $f" > "$W/card/$f"; done
had=$(player)
mkdir_seed() { mkdir -p "$W/seed/Saves" "$W/seed/Bios" "$W/seed/Roms/NES"; }   # the image's empty folders
mkinit test 2.8.12; mkseed 2.8.14-test 2.8.12 four; mkdir_seed; boot test > /dev/null
ck "a test image leaves every file of the player's" "$(player)" "$had"
mkinit release 2.8.13; mkseed 2.8.14-test 2.8.13; mkdir_seed; boot release > /dev/null
ck "and so does a release" "$(player)" "$had"
# A release is as before: not over a higher card, a test image's leftover
# TESTIMAGE file on the card notwithstanding
mkinit release 2.8.11; mkseed 2.8.12-test 2.8.11
ck "a release never over a higher one" "$(boot release)" "build 2.8.14-test "
# The rule is a test image's only, and goes in once
mkinit release 2.8.12
ck "a release's init has no test image rule" "$(grep -c 'a test image, over any other build' "$W/init.release" || true)" "0"
if sh "$ROOT/tools/testimage-rule.sh" "$W/init.test" 2> /dev/null; then
	echo "FAIL: the rule went in twice"; fail=1
else
	echo "ok:   the rule goes in once"
fi
[ "$fail" = 0 ] && echo "ok: a test image's boot rule" || { echo "FAILED: a test image's boot rule"; exit 1; }
