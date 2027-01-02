#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""ChaOS: a shelf's color, changed on its Plain Jane card: the card's rule and
mark are drawn in it, and systems.cfg's accent is the same one.

    tools/recolorcards.py DC.png E95B1F 5AB4FA

A pixel between the old color and the card's ground (a soft edge, a half tone)
moves as far as it is made of the old color; any other color on the card, the
Neo Geo Pocket Color's red or the Game Gear's ovals, stays."""
import os
import sys

import numpy as np
from PIL import Image

CARDS = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "res", "cards", "classic")
GROUND = np.array([0x1D, 0x22, 0x2E], float)


def rgb(h):
    return np.array([int(h[i:i + 2], 16) for i in (0, 2, 4)], float)


def main():
    name, old, new = sys.argv[1], rgb(sys.argv[2]), rgb(sys.argv[3])
    path = os.path.join(CARDS, name)
    im = Image.open(path)
    mode = im.mode
    px = np.array(im.convert("RGBA"), float)
    d = old - GROUND
    a = ((px[..., :3] - GROUND) @ d) / (d @ d)
    far = np.linalg.norm(px[..., :3] - GROUND - a[..., None] * d, axis=-1)
    take = (a > 0.06) & (a < 1.06) & (far < 14)
    px[..., :3] += np.where(take, np.clip(a, 0, 1), 0)[..., None] * (new - old)
    out = Image.fromarray(np.clip(px + 0.5, 0, 255).astype("uint8"), "RGBA")
    out.convert(mode).save(path, optimize=True)
    print(name, "%d pixels" % take.sum())


main()
