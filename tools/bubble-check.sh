#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# ChaOS: a menu's chosen row, drawn in every theme, with Glass and without:
# its words and its arrow are inside its bubble and on the middle of it (the
# maintainer, 2027-01-01: the arrows sat on the edge of it, half outside).
# The launcher says so itself, TORTOS_FITSPY=1 (bubble_spy, src/main.c).
set -e
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
mkdir -p "$T/root" "$T/ud" "$T/card" "$T/roms/Game Boy"
cp config/systems.cfg "$T/root/"; : > "$T/roms/Game Boy/A Game.gb"
rows=0
for theme in classic fancy media pixel pixelbig pixelburst; do
	rm -f "$T"/ud/tortos.db*
	python3 - "$T/ud/tortos.db" $theme <<'P'
import sqlite3, sys
c = sqlite3.connect(sys.argv[1])
c.execute("CREATE TABLE settings(key TEXT PRIMARY KEY NOT NULL, value TEXT NOT NULL)")
c.execute("INSERT INTO settings VALUES('cards', ?)", (sys.argv[2],))
c.commit()
P
	for glass in off purple; do
		for a in "--menu 0" "--menu 2" "--menu 3" "--menu 4" "--syspage 0" "--syspage 4" "--page 11 0" "--page 12 1" "--page 5 1" "--page 4 0" "--page 8 2" "--crt 0" "--appearance 0" \
		         "--appearance 2" "--appearance 3" "--appearance 5" "--shelves 0" "--shelves 2" "--shelves 3" "--shelves 5" "--netpage 1" \
		         "--screen games --menu 2" "--screen games --gmenu 0" "--screen games --gmenu 1" "--screen games --gmpage 2 --gmenu 1" "--screen games --page 99 1" \
		         "--scrtest 1" "--scrtest 10" "--scrtest 20" "--scrtest 30" "--scrtest 40" "--scrtest 50" "--scrtest 60" "--scrtest 70" \
		         "--scrtest 81" "--scrtest 90"; do
			TORTOS_FITSPY=1 TORTOS_LIGHTS=pro TORTOS_ROOT=$T/root TORTOS_ROMS=$T/roms TORTOS_CARD=$T/card TORTOS_USERDATA=$T/ud TORTOS_SHARED=$T/root \
				TORTOS_FONT=res/fonts/menu.ttf TORTOS_NAMES=res/fonts/names SDL_VIDEODRIVER=offscreen \
				./build-native/tortos --shot "$T/x.png" --glass $glass $a 2>&1 | grep -o 'BUBBLE .*' > "$T/out" || true
			rows=$((rows + $(wc -l < "$T/out")))
			if grep -q 'BUBBLE OUT' "$T/out"; then
				echo "FAIL: $theme, glass $glass, $a: $(grep 'BUBBLE OUT' "$T/out" | head -2 | tr '\n' ';')" >&2; bad=1
			fi
		done
	done
done
[ "$rows" -gt 250 ] || { echo "FAIL: only $rows looked at" >&2; exit 1; }
[ -z "$bad" ] || exit 1
echo "ok: $rows words and arrows, each inside its bubble and on the middle of it"
