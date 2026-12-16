#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# ChaOS: every card set loaded from files (src/cards.h, a dir under
# res/cards/) has a card for every system in systems.cfg and for the shelves
# that aren't systems. A set of objects (not labeled: Fancy Pants' kind) is
# framed as src/cards.h's "ONE CONVENTION" says: wider than tall cropped to
# its art, otherwise a square canvas, at most 384. A missing
# card is drawn as Plain Jane's, which in a set of photographs reads as a
# mistake. Written for Physical Media (2.8.14-test), the first set ChaOS
# ships whole rather than on top of TortOS's.
ROOT=${1:-.}
bad=0
# "dir labeled" for each set with a directory
sets=$(sed -n 's/^[[:space:]]*{ "[a-z]*", *"\([a-z]\{1,\}\)", *"[^"]*", *\([a-z]*\),.*/\1:\2/p' "$ROOT/src/cards.h")
[ -n "$sets" ] || { echo "card sets: none found in src/cards.h" >&2; exit 1; }
cards=$(awk -F'|' '$1=="sys"{gsub(/[ \t]/,"",$6); print $6}' "$ROOT/config/systems.cfg")
for sl in $sets; do
	set=${sl%%:*} labeled=${sl#*:} was=$bad bad=0
	for c in $cards FAVORITES.png LORE.png MUSE.png RECENT.png; do
		f=$ROOT/res/cards/$set/$c
		if [ ! -s "$f" ]; then echo "card sets: $set has no $c" >&2; bad=1; continue; fi
		[ "$labeled" = false ] || continue
		# the PNG's own header (IHDR), so the check needs nothing installed:
		# PIL isn't on the checks runner (the first run failed for it)
		python3 -I - "$f" <<'PY' || bad=1
import struct, sys
f = sys.argv[1]
with open(f, "rb") as fh:
    head = fh.read(26)
ok = len(head) == 26 and head[:8] == b"\x89PNG\r\n\x1a\n" and head[12:16] == b"IHDR"
w, h = struct.unpack(">II", head[16:24]) if ok else (0, 0)
rgba = ok and head[24] == 8 and head[25] == 6
if not (rgba and max(w, h) <= 384 and w >= h):
    print(f"card sets: {f} is {w}x{h}{'' if rgba else ', not 8-bit RGBA'}: RGBA, at most 384, wide or square", file=sys.stderr)
    sys.exit(1)
PY
	done
	[ $bad -eq 0 ] && echo "ok: $set has every card"
	[ $was -eq 0 ] || bad=1
done
[ $bad -eq 0 ] || { echo "card sets: FAILED" >&2; exit 1; }
