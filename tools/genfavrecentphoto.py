#!/usr/bin/env python3
"""Cut Favorites' and Recently Played's cards in Fancy Pants from photographs
supplied by SkyWalker541 (res/cards/fancy/SOURCE.md):

  FAVORITES.png  from source/favorites-heart.jpg, a red heart, matte
  RECENT.png     from source/recent-clock.jpg, a mid-century wall clock
                 (its second, 2026-12-12: the first is in the history)

Each on a light studio backdrop. A rough outline first, each by what tells it
from its backdrop: the heart by its red, which its grey shadow and the caption
tag under it don't have; the clock by its case's edge (rough_clock). Its largest piece, filled, seeds GrabCut in a narrow band;
the result is smoothed, pulled in a pixel and feathered one, the colours
cleaned of speckle and lightly sharpened, and the card trimmed, longest side
96% of 384, centred, as the set is (tools/genportsphoto.py, genmusephoto.py).

    tools/genfavrecentphoto.py [outdir]
"""
import os
import sys

import cv2
import numpy as np
from PIL import Image, ImageFilter
from scipy import ndimage

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "res", "cards", "fancy", "source")
OUT = os.path.join(ROOT, "res", "cards", "fancy")


def rough_heart(a):
    return (a[..., 0] - a[..., 1]) > 30


def rough_clock(a):
    """The clock's case on its wall, by its edge. The wall is no white but a
    grey one, lighter at the top, and the case's cream comes within a few
    levels of it at its lit corner, so no colour tells them apart. The edge
    does: the case meets the wall in a step, its shadow fades in softly. Rays
    from the dial's centre each take the outermost step steeper than STEP
    (the grey smoothed over 2 px), and those radii, a median over 13 rays
    against the shadow's specks, make the outline. The clock of 2.7.7 to
    2.8.14, on a white wall, was "any step from white"."""
    STEP, RAYS, OPEN = 12.0, 720, 30
    g = cv2.GaussianBlur(a.mean(-1).astype(np.float32), (0, 0), 2.0)
    mag = np.hypot(cv2.Sobel(g, cv2.CV_32F, 1, 0, ksize=3), cv2.Sobel(g, cv2.CV_32F, 0, 1, ksize=3))
    h, w = g.shape
    # the dial's centre: the middle of what isn't wall, roughly
    dark = (255 - a.min(-1)) > 40
    ys, xs = np.nonzero(dark)
    cy, cx = (ys.min() + ys.max()) / 2.0, (xs.min() + xs.max()) / 2.0
    reach = int(min(h, w) * 0.55)
    r = np.arange(reach // 3, reach)
    t = 2 * np.pi * np.arange(RAYS) / RAYS
    rs = np.empty(RAYS)
    for k in range(RAYS):
        x = np.clip((cx + r * np.cos(t[k])).astype(int), 0, w - 1)
        y = np.clip((cy + r * np.sin(t[k])).astype(int), 0, h - 1)
        hit = np.nonzero(mag[y, x] > STEP)[0]
        rs[k] = r[hit[-1]] if len(hit) else r[0]
    rs = ndimage.median_filter(rs, size=13, mode="wrap")
    pts = np.stack([cx + rs * np.cos(t), cy + rs * np.sin(t)], -1).round().astype(np.int32)
    m = np.zeros((h, w), np.uint8)
    cv2.fillPoly(m, [pts], 1)
    # the contact shadow under the case has a step too, and a thin strip of
    # it came with the outline: opened by a disc wider than the strip and far
    # narrower than the case's rounded corners, which it leaves as they are
    disc = cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (OPEN * 2 + 1, OPEN * 2 + 1))
    m = cv2.morphologyEx(m, cv2.MORPH_OPEN, disc)
    return m.astype(bool)


# name, source, rough outline, how far inside and outside it GrabCut may
# move the edge (px of the source), and how much the edge it finds is
# smoothed (sigma, px of the source). The clock's outline runs out along its
# contact shadow at the lower corners, and the shadow's grey against the
# case's cream is GrabCut's to tell apart, given room; its case is textured,
# and GrabCut's edge follows the texture in bumps a card's pixel or two high
# unless smoothed over about as much as its source is larger than the card;
# and, last, its outline is redrawn as one smooth curve round its centre
# (polar_smooth), which a rounded square takes and a heart's cleft would not
CARDS = [
    ("FAVORITES.png", "favorites-heart.jpg", rough_heart, 8, 6, 2.0, False),
    ("RECENT.png", "recent-clock.jpg", rough_clock, 40, 6, 9.0, True),
]


def largest(m):
    lab, n = ndimage.label(m)
    return ndimage.binary_fill_holes(lab == 1 + np.argmax(ndimage.sum(m, lab, range(1, n + 1))))


def polar_smooth(m, rays=1440, sigma=6.0):
    """The shape's edge as its radius at each angle round its centre, those
    radii smoothed across sigma rays, and filled again: a bump of a few
    pixels in the edge goes, a corner as broad as a rounded square's stays.
    Only for a shape every ray leaves once."""
    ys, xs = np.nonzero(m)
    cy, cx = (ys.min() + ys.max()) / 2.0, (xs.min() + xs.max()) / 2.0
    h, w = m.shape
    t = 2 * np.pi * np.arange(rays) / rays
    r = np.arange(0, int(np.hypot(h, w)))
    rs = np.empty(rays)
    for k in range(rays):
        x = (cx + r * np.cos(t[k])).astype(int)
        y = (cy + r * np.sin(t[k])).astype(int)
        ok = (x >= 0) & (x < w) & (y >= 0) & (y < h)
        inside = np.zeros(len(r), bool)
        inside[ok] = m[y[ok], x[ok]]
        hit = np.nonzero(inside)[0]
        rs[k] = r[hit[-1]] if len(hit) else 0
    rs = ndimage.gaussian_filter1d(rs, sigma, mode="wrap")
    pts = np.stack([cx + rs * np.cos(t), cy + rs * np.sin(t)], -1).round().astype(np.int32)
    out = np.zeros((h, w), np.uint8)
    cv2.fillPoly(out, [pts], 1)
    return out.astype(bool)


def cut(src_path, rough_fn, out_path, inside=8, outside=6, sigma=2.0, polar=False):
    src = Image.open(src_path).convert("RGB")
    a = np.asarray(src).astype(int)
    rough = largest(rough_fn(a))

    mask = np.full(rough.shape, cv2.GC_PR_BGD, np.uint8)
    mask[rough] = cv2.GC_PR_FGD
    mask[ndimage.binary_erosion(rough, iterations=inside)] = cv2.GC_FGD
    mask[~ndimage.binary_dilation(rough, iterations=outside)] = cv2.GC_BGD
    img = cv2.cvtColor(np.asarray(src), cv2.COLOR_RGB2BGR)
    cv2.grabCut(img, mask, None, np.zeros((1, 65)), np.zeros((1, 65)), 5, cv2.GC_INIT_WITH_MASK)
    obj = largest((mask == cv2.GC_FGD) | (mask == cv2.GC_PR_FGD))
    smooth = ndimage.gaussian_filter(obj.astype(float), sigma) > 0.5
    if polar:
        smooth = polar_smooth(smooth)
    smooth = ndimage.binary_erosion(smooth, iterations=1)
    alpha = ndimage.gaussian_filter(smooth.astype(float), 0.8)

    out = src.filter(ImageFilter.MedianFilter(3)).filter(
        ImageFilter.UnsharpMask(radius=1.2, percent=55, threshold=2))
    out.putalpha(Image.fromarray((alpha * 255).astype(np.uint8)))
    out = out.crop(out.getchannel("A").getbbox())
    k = 369.0 / max(out.size)
    out = out.resize((round(out.width * k), round(out.height * k)), Image.LANCZOS)
    card = Image.new("RGBA", (384, 384), (0, 0, 0, 0))
    card.paste(out, ((384 - out.width) // 2, (384 - out.height) // 2), out)
    card.save(out_path)
    print(out_path, "ink", card.getchannel("A").getbbox())


def main(outdir):
    for name, src, fn, inside, outside, sigma, polar in CARDS:
        cut(os.path.join(SRC, src), fn, os.path.join(outdir, name), inside, outside, sigma, polar)


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else OUT)
