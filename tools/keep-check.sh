#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# ChaOS: the first start of a new version, and the starts after it, keep
# Favorites, Recently Played, saves and states, however the launcher ends: by
# itself, or cut off. (The maintainer, 2026-12-31, after they looked lost on an
# update.) Needs `make native`.
ROOT=$(cd "$(dirname "$0")/.." && pwd); cd "$ROOT" || exit 1
S=$(mktemp -d); trap 'rm -rf "$S"' EXIT
bad=0
ck() { if [ "$1" = "$2" ]; then echo "ok   $3"; else echo "FAIL $3: $1, not $2"; bad=1; fi; }
mkdir -p "$S/root" "$S/roms/NES" "$S/card/Saves/States/NES" "$S/ud" "$S/shared/.tortos"
cp config/systems.cfg "$S/root/"
for g in A B C; do : > "$S/roms/NES/Game $g.nes"; echo "save $g" > "$S/card/Saves/Game $g.srm"; echo "state $g" > "$S/card/Saves/States/NES/Game $g.1.state"; done
echo 2.9.6-test > "$S/ud/cleanup"
DB=$S/shared/.tortos/library.db
q() { python3 - "$DB" "$1" <<'P'
import sqlite3, sys
d = sqlite3.connect(sys.argv[1]); c = d.execute(sys.argv[2]); print(*[r[0] for r in c.fetchall()], sep=","); d.commit()
P
}
q "CREATE TABLE settings(key TEXT PRIMARY KEY NOT NULL, value TEXT NOT NULL)" > /dev/null
for g in A B; do q "INSERT INTO settings VALUES('fav.NES	Game $g.nes','1')" > /dev/null
	q "INSERT INTO settings VALUES('sess.179800000$(printf %d "'$g").5.NES	Game $g.nes','300	quit')" > /dev/null; done
files() { (cd "$S/card/Saves" && find . -type f -exec md5sum {} + | sort -k2 | md5sum); }
had=$(files)
run() {
	TORTOS_ROOT=$S/root TORTOS_ROMS=$S/roms TORTOS_CARD=$S/card TORTOS_USERDATA=$S/ud TORTOS_SHARED=$S/shared \
		TORTOS_FONT=res/fonts/menu.ttf SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy timeout -s "$1" 5 ./build-native/tortos > "$S/log" 2>&1
}
for how in TERM KILL KILL TERM; do
	run $how
	grep -q 'logs: session' "$S/log"; ck $? 0 "the launcher started ($how)"
	ck "$(q "SELECT count(*) FROM settings WHERE key LIKE 'fav.%'")" 2 "both favorites there"
	ck "$(q "SELECT count(*) FROM settings WHERE key LIKE 'sess.%'")" 2 "both games played there"
	ck "$(files)" "$had" "every save and state as it was"
done
exit $bad
