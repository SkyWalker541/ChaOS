#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# ChaOS: builds and runs launcher-check.py. `launcher-check.sh [<Deadcast's source>]`:
# the shipped tarball's without one.
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
D=$(mktemp -d); trap 'rm -rf "$D"' EXIT
SRC=$1
if [ -z "$SRC" ]; then
	tar -xJf "$ROOT/dist/brick/deadcast-source.tar.xz" -C "$D" --wildcards '*/core/deadcast/launcher.*' '*/core/audio/audiostream.cpp'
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
python3 "$ROOT/tools/launcher-check.py" "$D/game" "$D/w"
