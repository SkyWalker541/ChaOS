#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# ChaOS: an open ebook is an e-reader: its options are in the book's own
# colors and flat, the same with Glass on as off (the maintainer, 2027-01-01:
# the Y menu had a Glass window over the page, in the plastic's color).
set -e
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
mkdir -p "$T/root" "$T/ud" "$T/card/Music" "$T/card/Audiobooks" "$T/roms"
cp config/systems.cfg "$T/root/"
# a book, for Lore to be there at all
mkdir -p "$T/card/Audiobooks/Someone/A Book"; : > "$T/card/Audiobooks/Someone/A Book/01.mp3"
for c in 0 1 2 3 4; do
	for g in off purple smoke; do
		TORTOS_ROOT=$T/root TORTOS_ROMS=$T/roms TORTOS_CARD=$T/card TORTOS_USERDATA=$T/ud TORTOS_SHARED=$T/root \
			TORTOS_FONT=res/fonts/menu.ttf TORTOS_NAMES=res/fonts/names SDL_VIDEODRIVER=offscreen \
			./build-native/tortos --shot "$T/$c-$g.png" --glass $g --cl 1,92,$c,2 > /dev/null 2>&1 || true
	done
done
python3 - "$T" <<'P'
import sys
from PIL import Image, ImageDraw
def pic(c, g):
    im = Image.open('%s/%d-%s.png' % (sys.argv[1], c, g)).convert('RGB')
    ImageDraw.Draw(im).rectangle((0, 0, 220, 60), fill=0)      # the clock moves on between two
    return im
seen = set()
for c in range(5):
    off = pic(c, 'off')
    for g in ('purple', 'smoke'):
        if pic(c, g).tobytes() != off.tobytes(): sys.exit('FAIL: with Glass (%s), a book in colors %d is not as without' % (g, c))
    seen.add(off.getpixel((512, 600)))
if len(seen) != 5: sys.exit('FAIL: five colors, and %d pages told apart' % len(seen))
P
echo "ok: an open ebook is in its own colors, and never Glass"
