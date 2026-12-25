#!/usr/bin/env python3
"""Cut the Physical Media theme's pictures out of their backgrounds, for
tools/genmediacards.py to frame (res/cards/media/SOURCE.md).

    python3 tools/cutmedia.py <folder of pictures> <folder for the PNGs>

The pictures are named by system (GB.jpg, GENESIS.jpg...), each a cartridge,
card or disc on plain black, or on white (told by the corners). Only what
joins the picture's edge is background, so black inside the art stays. A disc
is cut by the circle fitted to its rim, with its middle hole; the rest by
their own outline, whatever its shape, less stray specks and the last pixel
of the edge, where the background is mixed in. Never by a straight line: a
label's rim, a shoulder or a step is part of the media. Needs OpenCV and NumPy.
"""
import glob
import os
import sys

import cv2
import numpy as np

DISCS = ("PS", "DC")
BLACK = 7           # the backgrounds are 0 to 3; the darkest plastic is 9
PALE = ("GB", "PCE", "SNES")   # light plastic all round: the dark beside it is not theirs
EDGE = 1            # pixels taken off the outline, of about 2000 across

def outside(bg):
    """The background that joins the edge of the picture."""
    p = cv2.copyMakeBorder(bg.astype(np.uint8), 1, 1, 1, 1,
                           cv2.BORDER_CONSTANT, value=1)
    _, lab = cv2.connectedComponents(p, connectivity=4)
    return (lab == lab[0, 0])[1:-1, 1:-1]


def biggest(m):
    _, lab, st, _ = cv2.connectedComponentsWithStats(m.astype(np.uint8), connectivity=4)
    return lab == 1 + int(np.argmax(st[1:, cv2.CC_STAT_AREA]))


def circle(m):
    """Centre and radius of the outline of m, by least squares, less strays."""
    c = max(cv2.findContours(m.astype(np.uint8), cv2.RETR_EXTERNAL,
                             cv2.CHAIN_APPROX_NONE)[0], key=len)[:, 0, :].astype(float)
    for _ in range(6):
        a = np.c_[2 * c, np.ones(len(c))]
        x, y, k = np.linalg.lstsq(a, (c ** 2).sum(1), rcond=None)[0]
        r = np.sqrt(k + x * x + y * y)
        d = np.abs(np.hypot(c[:, 0] - x, c[:, 1] - y) - r)
        c = c[d <= max(1.0, 2 * d.std())]
    return x, y, r


def disc_alpha(im):
    h, w = im.shape[:2]
    v = cv2.GaussianBlur(im.max(2), (5, 5), 0)
    x, y, r = circle(biggest(~outside(v <= BLACK)))
    # the hole: the black that joins the middle
    _, lab = cv2.connectedComponents((v <= BLACK).astype(np.uint8), connectivity=4)
    hx, hy, hr = circle(lab == lab[int(y), int(x)])
    if not 0.10 * r < hr < 0.16 * r:       # 15 mm of 120
        raise SystemExit(f"a disc's hole of {hr / r:.2f} of its size")
    yy, xx = np.mgrid[:h, :w]
    a = np.clip(r - EDGE - np.hypot(xx - x, yy - y) + .5, 0, 1)
    return a * np.clip(np.hypot(xx - hx, yy - hy) - hr - EDGE + .5, 0, 1)


def cart_alpha(im, n):
    h, w = im.shape[:2]
    white = np.median([im[3, 3].min(), im[3, -4].min(), im[-4, 3].min()]) > 128
    if white:
        # Grey and light is the background. The shadow under and to the right
        # of the cartridge is darker than the shine on its shoulders, so it is
        # told by where it is.
        s = cv2.GaussianBlur(im, (3, 3), 0).astype(int)
        yy, xx = np.mgrid[:h, :w]
        least = np.where((yy > h * 0.96) | (xx > w * 0.985), 85, 175)
        bg = (s.min(2) > least) & (s.max(2) - s.min(2) < 30)
    else:
        v = cv2.GaussianBlur(im.max(2), (3, 3), 0)
        bg = v <= BLACK
        if n in PALE:
            # the dark right beside the background goes with it, and no
            # further: a groove between two ribs is as dark, and is theirs
            out = outside(bg).astype(np.uint8)
            out = cv2.copyMakeBorder(out, 1, 1, 1, 1, cv2.BORDER_CONSTANT, value=1)
            near = cv2.dilate(out, np.ones((11, 11), np.uint8))[1:-1, 1:-1]
            bg |= (v <= 70) & (near > 0)
        if n == "SNES":
            # its black label runs off the top of the picture and is no
            # background; only its sides are cut by colour
            bg[:, int(w * 0.157):int(w * 0.845)] = False
    m = biggest(~outside(bg)).astype(np.uint8)
    # where the art runs off the picture it is whole there, not an edge
    pad = 40
    m = cv2.copyMakeBorder(m, pad, pad, pad, pad, cv2.BORDER_REPLICATE)
    k = lambda x: cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (x, x))
    m = cv2.morphologyEx(m, cv2.MORPH_CLOSE, k(5))
    if n == "GENESIS":
        # its underside fades into the black in crumbs: joined, not cut off
        y = pad + h - 45
        m[y:] = cv2.morphologyEx(m, cv2.MORPH_CLOSE, np.ones((1, 121), np.uint8))[y:]
    m = biggest(cv2.morphologyEx(m, cv2.MORPH_OPEN, k(5))).astype(np.uint8)
    m = cv2.erode(m, k(2 * EDGE + 1))
    a = cv2.GaussianBlur(m.astype(np.float32), (0, 0), 1.5)
    a = np.clip((a - .5) * 3 + .5, 0, 1)   # smooth outline, one-pixel edge
    return a[pad:-pad, pad:-pad]


def main():
    if len(sys.argv) != 3:
        raise SystemExit(__doc__)
    os.makedirs(sys.argv[2], exist_ok=True)
    for f in sorted(glob.glob(os.path.join(sys.argv[1], "*.jpg"))):
        n = os.path.splitext(os.path.basename(f))[0]
        im = cv2.imread(f)
        a = disc_alpha(im) if n in DISCS else cart_alpha(im, n)
        out = np.dstack([im, np.rint(a * 255).astype(np.uint8)])
        cv2.imwrite(os.path.join(sys.argv[2], n + ".png"), out)
        print("cut", n)


if __name__ == "__main__":
    main()
