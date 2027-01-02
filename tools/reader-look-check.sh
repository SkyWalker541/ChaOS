#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# ChaOS: an open ebook is an e-reader: its options are in the book's own
# colors and flat, the same with Appearance's Glass on as off (the maintainer, 2027-01-01:
# the Y menu had a Glass window over the page, in the plastic's color).
set -e
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
mkdir -p "$T/root" "$T/ud" "$T/card/Music" "$T/card/Audiobooks" "$T/roms"
cp config/systems.cfg "$T/root/"
# a book, for Lore to be there at all
mkdir -p "$T/card/Audiobooks/Someone/A Book"; : > "$T/card/Audiobooks/Someone/A Book/01.mp3"
# no clock: it moves on between two pictures
python3 - "$T/ud/tortos.db" <<'P'
import sqlite3, sys
c = sqlite3.connect(sys.argv[1])
c.execute("CREATE TABLE settings(key TEXT PRIMARY KEY NOT NULL, value TEXT NOT NULL)")
c.execute("INSERT INTO settings VALUES('status.clock', '0')")
c.commit()
P
for c in 0 1 2 3 4; do
	for g in off purple smoke; do
		TORTOS_ROOT=$T/root TORTOS_ROMS=$T/roms TORTOS_CARD=$T/card TORTOS_USERDATA=$T/ud TORTOS_SHARED=$T/root \
			TORTOS_FONT=res/fonts/menu.ttf TORTOS_NAMES=res/fonts/names SDL_VIDEODRIVER=offscreen \
			./build-native/tortos --shot "$T/$c-$g.png" --glass $g --cl 1,92,$c,2 > /dev/null 2>&1 || true
		cmp -s "$T/$c-off.png" "$T/$c-$g.png" ||
			{ echo "FAIL: with Glass ($g), a book in colors $c is not as without" >&2; exit 1; }
	done
done
# its own Glass: seen, and of its own paper, whatever Appearance's is
for c in 10 11 12 13 14; do
	for g in off purple; do
		TORTOS_ROOT=$T/root TORTOS_ROMS=$T/roms TORTOS_CARD=$T/card TORTOS_USERDATA=$T/ud TORTOS_SHARED=$T/root \
			TORTOS_FONT=res/fonts/menu.ttf TORTOS_NAMES=res/fonts/names SDL_VIDEODRIVER=offscreen \
			./build-native/tortos --shot "$T/g$c-$g.png" --glass $g --cl 1,92,$c,2 > /dev/null 2>&1 || true
	done
	cmp -s "$T/g$c-off.png" "$T/g$c-purple.png" || { echo "FAIL: a book's own Glass changes with Appearance's" >&2; exit 1; }
	! cmp -s "$T/g$c-off.png" "$T/$((c - 10))-off.png" || { echo "FAIL: a book's own Glass isn't seen" >&2; exit 1; }
done
# and it is the book that was drawn: five colors, five pictures
n=$(cksum "$T"/?-off.png | cut -d' ' -f1 | sort -u | wc -l)
[ "$n" -eq 5 ] || { echo "FAIL: five colors, and $n pictures" >&2; exit 1; }
echo "ok: an open ebook is in its own colors, and its Glass is its own"
