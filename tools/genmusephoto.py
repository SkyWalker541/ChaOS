#!/usr/bin/env python3
"""Cut res/cards/fancy/MUSE.png, Muse's card in Fancy Pants (and Physical
Media's, which takes it), from res/cards/fancy/source/muse-ipod.png: a
first-generation iPod (2001) at the set's 3/4 angle, its screen blank, the
maintainer's cleaner picture of 2026-12-16 (res/cards/fancy/SOURCE.md).

It arrives cut already, on transparency, but not cleanly: its body is
faintly see-through in some 81,000 scattered pixels (alpha 247 to 254, the
shelf behind would show through in specks), 238 specks lie outside it, and
the colour under the transparency is black, which a feathered edge would draw
as a dark fringe. So: the body is the one piece its alpha makes at half,
filled and wholly opaque; its outline smoothed (a 2 px gaussian, so the
corners stay the device's), pulled in a pixel so nothing of the old edge
rims it, and feathered a pixel; and the colours at its edge carried outward
under the feather, so it fades into its own colour, not black. The colours
are the picture's, sharpened lightly at the card's size. Then trimmed, longest side 96% of 384, centred, in the 384 canvas.

    tools/genmusephoto.py [out]
"""
import os
import sys

import numpy as np
from PIL import Image, ImageFilter
from scipy import ndimage

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "res", "cards", "fancy", "source", "muse-ipod.png")
OUT = os.path.join(ROOT, "res", "cards", "fancy", "MUSE.png")


def largest(m):
    lab, n = ndimage.label(m)
    return ndimage.binary_fill_holes(lab == 1 + np.argmax(ndimage.sum(m, lab, range(1, n + 1))))


def main(out_path):
    src = np.asarray(Image.open(SRC).convert("RGBA"))
    obj = largest(src[..., 3] >= 128)
    smooth = ndimage.gaussian_filter(obj.astype(float), 2.0) > 0.5
    smooth = ndimage.binary_erosion(smooth, iterations=1)
    alpha = ndimage.gaussian_filter(smooth.astype(float), 0.8)
    alpha[smooth & ndimage.binary_erosion(smooth, iterations=2)] = 1.0

    # every pixel's colour from the nearest pixel well inside the body
    core = ndimage.binary_erosion(smooth, iterations=1)
    _, (iy, ix) = ndimage.distance_transform_edt(~core, return_indices=True)
    rgb = src[..., :3][iy, ix]

    # no median here, as the photographs had: this picture has no speckle,
    # and a median broke its thin highlights into a serrated edge along the
    # top. Sharpened lightly once at the card's size instead (below)
    out = Image.fromarray(rgb.astype(np.uint8), "RGB")
    out.putalpha(Image.fromarray(np.clip(alpha * 255 + 0.5, 0, 255).astype(np.uint8)))
    out = out.crop(out.getchannel("A").getbbox())
    k = 369.0 / max(out.size)
    size = (round(out.width * k), round(out.height * k))
    # the colour by Lanczos, the alpha by area: Lanczos rang 3 to 4 px into
    # the body (alpha 249-253 there), which area averaging can't
    a = out.getchannel("A").resize(size, Image.BOX)
    out = out.convert("RGB").resize(size, Image.LANCZOS).filter(
        ImageFilter.UnsharpMask(radius=0.8, percent=40, threshold=2))
    out.putalpha(a)
    card = Image.new("RGBA", (384, 384), (0, 0, 0, 0))
    card.paste(out, ((384 - out.width) // 2, (384 - out.height) // 2), out)
    card.save(out_path)
    print(out_path, card.size, "ink", card.getchannel("A").getbbox())


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else OUT)
