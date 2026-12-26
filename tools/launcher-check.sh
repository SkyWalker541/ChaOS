#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# ChaOS: builds and runs launcher-check.py. `launcher-check.sh [<Deadcast's source>]`:
# the shipped tarball's without one.
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
D=$(mktemp -d); trap 'rm -rf "$D"' EXIT
SRC=$1
if [ -z "$SRC" ]; then
	tar -xJf "$ROOT/dist/brick/deadcast-source.tar.xz" -C "$D" --wildcards '*/core/deadcast/launcher.*' '*/core/audio/audiostream.*' '*/core/audio/audiobackend_sdl2.cpp'
	SRC=$(dirname "$(dirname "$(dirname "$(find "$D" -name launcher.cpp)")")")
fi
mkdir -p "$D/i"
cp "$ROOT/tools/deadcast/standin.h" "$SRC/core/deadcast/launcher.h" "$SRC/core/deadcast/launcher.cpp" "$ROOT/tools/deadcast/launcher-game.cpp" "$D/i/"
for h in $(sed -n 's/^#include "\(.*\)"/\1/p' "$D/i/launcher.h" "$D/i/launcher.cpp" | grep -v '^launcher.h$'); do
	mkdir -p "$D/i/$(dirname "$h")"; echo '#include "standin.h"' > "$D/i/$h"
done
${CXX:-c++} -std=gnu++20 -Wall -Wextra -O1 ${SAN:-} -I"$D/i" -o "${GAME_OUT:-$D/game}" "$D/i/launcher.cpp" "$D/i/launcher-game.cpp" -lpthread
[ -z "$GAME_OUT" ] || exit 0
# when the speaker's amplifier is let go
sed -n '/^static std::atomic<bool> firstLoadOn;/,/^void WriteSample/p' "$SRC/core/audio/audiostream.cpp" | sed '$d' > "$D/i/amp.inc"
cp "$ROOT/tools/deadcast/amp-check.cpp" "$D/i/"
${CXX:-c++} -std=gnu++20 -Wall -Wextra -O1 ${SAN:-} -I"$D/i" -o "$D/amp" "$D/i/amp-check.cpp"
"$D/amp"
# its sound with the launcher's music on: no device, and still on time
if pkg-config --exists sdl2 2> /dev/null; then
	mkdir -p "$D/q"
	cp "$ROOT/tools/deadcast/standin.h" "$ROOT/tools/deadcast/quiet-check.cpp" "$SRC/core/audio/audiostream.h" "$D/q/"
	sed -e '/^#include "\(audiostream\)\.h"/!{/^#include "/d;}' "$SRC/core/audio/audiobackend_sdl2.cpp" > "$D/q/backend.inc"
	sed -i '/^#include "types.h"/d' "$D/q/audiostream.h"
	${CXX:-c++} -std=gnu++20 -O1 ${SAN:-} -I"$D/q" $(pkg-config --cflags sdl2) -o "$D/quiet" "$D/q/quiet-check.cpp" $(pkg-config --libs sdl2) -lpthread
	SDL_AUDIODRIVER=dummy "$D/quiet"
else
	echo "note: no SDL2 here: Deadcast's quiet sound not tried"
fi
python3 "$ROOT/tools/launcher-check.py" "$D/game" "$D/w"
