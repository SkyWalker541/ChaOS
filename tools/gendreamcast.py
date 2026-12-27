#!/usr/bin/env python3
"""The Dreamcast shelf's cards that aren't its disc (Physical Media's DC.png
is SkyWalker541's, res/cards/media/SOURCE.md):

  res/cards/classic/DC.png  Plain Jane: the console from above, flat: its round
                            lid and wedge, two buttons, four controller ports
  res/cards/fancy/DC.png    Fancy Pants: the console, cut from Evan Amos's
                            photograph (fancy/source/dreamcast-console.jpg),
                            public domain, on pure white

The photograph's backdrop is white to the last level and the console's own
white isn't quite: what is white and joined to the picture's corner is
backdrop, the console's highlights inside its outline are not. Then framed as the set is
(tools/genmediacards.py).

    tools/gendreamcast.py
"""
import io
import os

import numpy as np
from PIL import Image, ImageCms
from scipy import ndimage

import cardstyle

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CARDS = os.path.join(ROOT, "res", "cards")
SRC = os.path.join(CARDS, "fancy", "source", "dreamcast-console.jpg")
ORANGE = (0xE9, 0x5B, 0x1F)      # systems.cfg's accent: the disc's own orange
CLEAN = 4.0                      # pixels of the source, about five to the card's one
LONG = 369                       # 96% of the 384px frame


def classic():
    def mark(d, cx, cy, k, fill, cut):
        def P(*pts):
            return [(cx + x * k, cy + y * k) for x, y in pts]

        def disc(x, y, r, c):
            d.ellipse([cx + (x - r) * k, cy + (y - r) * k, cx + (x + r) * k, cy + (y + r) * k], fill=c)

        def box(x0, y0, x1, y1, r, c):
            d.rounded_rectangle([cx + x0 * k, cy + y0 * k, cx + x1 * k, cy + y1 * k], r * k, fill=c)

        G = 9                                          # every line's width
        # from above: the body, narrower at the back, and its front below it
        back = ((-104, -136), (104, -136))             # its back corners' centres
        d.polygon(P((-104, -150), (104, -150), (118, -138), (152, 78), (-152, 78), (-118, -138)), fill=fill)
        for x, y in back:
            disc(x, y, 14, fill)
        box(-152, 78 + G, 152, 146, 14, fill)
        d.rectangle([cx - 152 * k, cy + (78 + G) * k, cx + 152 * k, cy + 105 * k], fill=fill)
        # the lid: a ring, and the two seams from it to the back corners
        for x in (-1, 1):
            d.line(P((x * 62, -96), (x * 78, -152)), fill=cut, width=round(G * k))
        disc(0, -36, 100, cut)
        disc(0, -36, 100 - G, fill)
        # the wedge at the lid's front
        d.polygon(P((-40, 24), (40, 24), (0, 84)), fill=cut)
        d.polygon(P((-24, 24 + G), (24, 24 + G), (0, 69)), fill=fill)
        for x in (-1, 1):                              # Power and Open
            disc(x * 112, 44, 21, cut)
            disc(x * 112, 44, 21 - G, fill)
        for x in (-99, -33, 33, 99):                   # four controller ports
            box(x - 21, 104, x + 21, 129, 8, cut)

    cardstyle.card(ORANGE, "DREAMCAST", mark).save(os.path.join(CARDS, "classic", "DC.png"))


def fancy():
    im = Image.open(SRC)
    icc = im.info.get("icc_profile")
    im = im.convert("RGB")
    if icc:
        im = ImageCms.profileToProfile(im, ImageCms.ImageCmsProfile(io.BytesIO(icc)),
                                       ImageCms.createProfile("sRGB"), outputMode="RGB")
    raw = np.array(Image.open(SRC).convert("RGB")).min(2)
    lab, _ = ndimage.label(raw >= 250)
    fg = ndimage.binary_fill_holes(lab != lab[0, 0])
    lab, n = ndimage.label(fg)                         # the console alone, no speck
    fg = lab == 1 + np.argmax(ndimage.sum(fg, lab, range(1, n + 1)))
    fg = ndimage.binary_opening(fg, iterations=2)      # and no hair of JPEG along its edge
    # The seam at the back left is white to the top, so the backdrop ran down
    # into it and a piece looked cut away: closed, it is the console's again.
    y, x = np.ogrid[-9:10, -9:10]
    fg = ndimage.binary_closing(fg, x * x + y * y <= 81)
    # Only the backdrop goes: the cut is on the console's own outline, not
    # inside it (four pixels in, it lost its edges; the maintainer,
    # 2026-12-24). The outermost CLEAN pixels are console mixed with backdrop,
    # which showed as a beaded white rim on a dark shelf, so they take the
    # color of the nearest one that is all console.
    soft = ndimage.gaussian_filter((ndimage.gaussian_filter(fg.astype(np.float32), 4.0) > 0.5).astype(np.float32), 1.5)
    deep = ndimage.distance_transform_edt(soft > 0.5)
    _, (iy, ix) = ndimage.distance_transform_edt(deep < CLEAN, return_indices=True)
    rgb = np.array(im)
    near = rgb[iy, ix].astype(np.float32)
    near = np.stack([ndimage.gaussian_filter(near[..., c], 1.0) for c in range(3)], -1)
    rgb = np.where((deep < CLEAN)[..., None], near, rgb)
    im = Image.fromarray(np.dstack([rgb, soft * 255 + 0.5]).clip(0, 255).astype(np.uint8), "RGBA")
    im = im.crop(im.getchannel("A").point(lambda v: 255 if v > 8 else 0).getbbox())
    s = LONG / max(im.size)
    im = im.convert("RGBa").resize((round(im.width * s), round(im.height * s)),
                                   Image.LANCZOS).convert("RGBA")
    im.save(os.path.join(CARDS, "fancy", "DC.png"))    # wider than tall: cropped, no canvas


classic()
fancy()
