#!/bin/sh
# ChaOS: a card to take screenshots on, for the native build's --shot
# (make native; .github/workflows/shots.yml).
#
# Made from the repository alone: the root is res/ and config/systems.cfg, as
# the card carries them; every shelf gets a few games with invented names
# (empty files: the shelf reads names, not contents); no box art, saves or
# third-party pictures, so it can be made anywhere and nothing in it is
# anyone else's. Point the build at it with TORTOS_ROOT, TORTOS_ROMS,
# TORTOS_CARD, TORTOS_USERDATA and TORTOS_SHARED (tools/shot.sh does).
#
#   tools/mkstage.sh STAGE_DIR
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
S=${1:?usage: tools/mkstage.sh STAGE_DIR}
rm -rf "$S"
mkdir -p "$S/root" "$S/roms" "$S/card/Saves" "$S/card/Music" "$S/card/Cheats" "$S/ud"
cp -R "$ROOT/res/." "$S/root/"
cp "$ROOT/config/systems.cfg" "$S/root/systems.cfg"

# sys|name|folder|core|tag|card|accent|extensions|...
grep '^sys|' "$ROOT/config/systems.cfg" | while IFS='|' read -r _ _ folder _ _ _ _ exts _; do
	ext=${exts%%,*}
	[ -n "$folder" ] && [ -n "$ext" ] || continue
	mkdir -p "$S/roms/$folder"
	for g in "Hollow Keep" "Night Harbor" "Pip's Garden" "Starfold" "Tiny Tide"; do
		: > "$S/roms/$folder/$g.$ext"
	done
done
mkdir -p "$S/roms/Ports"
echo "stage: $(find "$S/roms" -type f | wc -l | tr -d ' ') games on $(ls "$S/roms" | wc -l | tr -d ' ') shelves in $S"
