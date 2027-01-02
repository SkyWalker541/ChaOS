#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""ChaOS: make check-shelfcolors. Every shelf has a color of its own: the
consoles' (config/systems.cfg), Muse's, Lore's, Favorites' and Recently
Played's (src/main.c). TurboGrafx-16's and Dreamcast's were 2 apart here, one
orange, and Favorites and Recently Played were both the Menu Color, another
(the maintainer, 2027-01-01). The distance is Oklab's, a hundred from black to
white; the closest two are to be 9.5 apart."""
import itertools
import math
import pathlib
import re
import sys

root = pathlib.Path(__file__).resolve().parent.parent


def lab(h):
    r, g, b = (((c / 255 + .055) / 1.055) ** 2.4 if c > 10 else c / 255 / 12.92 for c in (int(h[i:i + 2], 16) for i in (0, 2, 4)))
    l = (.4122214708 * r + .5363325363 * g + .0514459929 * b) ** (1 / 3)
    m = (.2119034982 * r + .6806995451 * g + .1073969566 * b) ** (1 / 3)
    s = (.0883024619 * r + .2817188376 * g + .6299787005 * b) ** (1 / 3)
    return (.2104542553 * l + .793617785 * m - .0040720468 * s, 1.9779984951 * l - 2.428592205 * m + .4505937099 * s,
            .0259040371 * l + .7827717662 * m - .808675766 * s)


color = {}
for line in (root / "config/systems.cfg").read_text().splitlines():
    if line.startswith("sys|"):
        f = line.split("|")
        color[f[1]] = f[7 - 1]
for name, rgb in re.findall(r"#define (MUSE|LORE|FAV|REC)_ACCENT\s+0x([0-9A-F]{6})u", (root / "src/main.c").read_text()):
    color[name] = rgb
bad = len(color) != 19
if bad:
    print("  FAIL: 19 shelves, and", len(color), "read")
pairs = sorted((math.dist(lab(color[a]), lab(color[b])) * 100, a, b) for a, b in itertools.combinations(color, 2))
for d, a, b in pairs:
    if d < 9.5:
        bad = True
        print("  FAIL: %s and %s are too alike: %.1f apart" % (a, b, d))
print("shelf colors:", "FAILED" if bad else "ok, the closest two %s and %s, %.1f apart" % (pairs[0][1], pairs[0][2], pairs[0][0]))
sys.exit(bad)
