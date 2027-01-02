#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# ChaOS: its own wallpapers (Appearance > Wallpaper), drawn here from nothing
# but this script into res/wallpapers; the same each time.
#
# They are parts of the system's look, not pictures, and each goes with every
# theme (the maintainer, 2027-01-02): the launcher's background color and a few
# steps lighter, the shapes the themes are made of - sheets, ridges, a disc's
# grooves, the pixels a name scatters into - with what there is to see beside the
# card and nothing shaped for one theme's card or behind the words. Cut Paper,
# which he kept, is the one in color.
#
#   tools/make-wallpapers.py [NAME ...]
#
# Needs numpy, scipy and Pillow.
import os, sys
import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter

OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "res", "wallpapers")
W, H = 1024, 768
Y, X = np.mgrid[0:H, 0:W].astype(float)
U, V = X / W, Y / H


def rgb(h):
    return np.array([int(h[i:i + 2], 16) for i in (0, 2, 4)], float)


def ramp(t, stops):
    """A gradient along t: [(at, "rrggbb"), ...]"""
    at = [s[0] for s in stops]
    c = np.array([rgb(s[1]) for s in stops])
    return np.stack([np.interp(t, at, c[:, k]) for k in range(3)], -1)


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def mix(im, c, k):
    k = np.asarray(k)[..., None]
    return im * (1 - k) + (rgb(c) if isinstance(c, str) else c) * k


def save(name, im, seed=1):
    # a little noise before it is rounded, or dark gradients show their steps
    im = im + np.random.default_rng(seed).uniform(-.9, .9, im.shape)
    Image.fromarray(im.clip(0, 255).round().astype("uint8")).save(os.path.join(OUT, name + ".jpg"), quality=95, subsampling=0, optimize=True)


def paper():
    im = np.ones((H, W, 3)) * rgb("16283a")
    # sheets of cut paper, from two corners, each with the shadow it throws
    for cx, cy, cols, seed in ((-.04, 1.06, ("1d4257", "22657a", "2f8f97", "7cc6b4", "f2e3c2"), 5),
                               (1.05, -.06, ("43304f", "7a3b5c", "c4515c", "f08a5d", "ffc98b"), 9)):
        ang = np.arctan2((V - cy) * .75, U - cx)
        dist = np.hypot(U - cx, (V - cy) * .75)
        r = np.random.default_rng(seed)
        for i, c in enumerate(cols):
            edge = .53 - .088 * i + .022 * np.sin(ang * (5 + i) + r.uniform(0, 6.28)) + .012 * np.sin(ang * (11 - i) + r.uniform(0, 6.28))
            im = mix(im, "04080e", .42 * smooth(.030, -.004, dist - edge))
            im = mix(im, c, smooth(.0008, -.0008, dist - edge))
    save("Cut Paper", im)



BG = np.array([23, 21, 28], float)      # UI_BG (src/ui.h)
SKY = np.array([.86, .93, 1.18])        # what is lighter is a little bluer, as the cards are


def up(k):
    """The background, k levels lighter"""
    return BG + SKY * 1.45 * np.asarray(k, float)[..., None]


def box(cx, cy, hw, hh, rad):
    """How far outside a rounded box each pixel is (inside is less than 0)"""
    qx, qy = np.abs(X - cx) - hw + rad, np.abs(Y - cy) - hh + rad
    return np.hypot(np.maximum(qx, 0), np.maximum(qy, 0)) + np.minimum(np.maximum(qx, qy), 0) - rad


def step(d, soft=.8):
    return smooth(soft, -soft, d)


def echo():
    """The screen's own shape, one sheet inside another, each a little lower"""
    k = np.full((H, W), 21.0)
    for i in range(1, 7):
        g = 34 * i - 2.2 * i * i
        d = box(W / 2, H / 2, W / 2 - g, H / 2 - g * .92, 26 + 7 * i)
        k = k * (1 - step(d)) + (21 - 3.1 * i) * step(d)
        k -= 6 * smooth(-30, 0, d) * (d < 0) * (1 - .5 * V)              # the one above, its shadow on this
        k += 4.5 * np.exp(-((d - 1.2) / 1.1) ** 2) * (.45 + .55 * V)      # and its edge, lit
    save("Echo", up(k))


def fold():
    """Flat sheets, folded over one another from the corners"""
    k = np.full((H, W), 2.0)
    for nx, ny, at, lv in ((.82, .57, .30, 7), (.93, .36, .17, 11), (.70, .71, .09, 15),
                           (-.82, -.57, -.74, 7), (-.90, -.43, -.87, 11), (-.66, -.75, -.93, 15)):
        d = ((U - 0) * nx + V * .75 * ny - at) * W
        k -= 6 * smooth(34, 0, d) * (d > 0)
        k = np.where(d < 0, lv + 5 * smooth(-190, 0, d), k)
        k += 4 * np.exp(-((d + 1) / 1.1) ** 2)
    save("Fold", up(np.clip(k, -6, 40)))


# ---- soft light ---------------------------------------------------------------
def studio():
    k = 2 + 17 * np.exp(-(((U - .5) / .46) ** 2 + ((V - .30) / .44) ** 2))
    bend = .70 + .035 * ((U - .5) / .5) ** 2                          # the backdrop curves into the floor
    d = V - bend
    k += -9 * np.exp(-(d / .060) ** 2) * (d < 0) - 9 * np.exp(-(d / .10) ** 2) * (d >= 0)
    k += 15 * np.exp(-(((U - .5) / .40) ** 2 + ((V - .86) / .085) ** 2))
    save("Studio", up(k))


def silk():
    k = np.full((H, W), 3.0)
    for i in range(6):                                               # long folds, falling away to each side
        y = .10 + .155 * i + .11 * np.sin(U * 3.3 + i * .55 - .6) + .035 * np.sin(U * 7.1 + i * 1.3)
        d = V - y
        k = np.where(d > 0, 3.5 + 15 * np.exp(-d / .085) * (.55 + .45 * np.sin(U * 2.6 + i * .9) ** 2), k - 5 * np.exp(d / .030))
    side = .45 + .55 * smooth(.08, .42, np.abs(U - .5))
    save("Silk", up(gaussian_filter(k, 1.1) * side))


# ---- molded plastic, and a disc --------------------------------------------------
def ridges():
    """Long ridges, as on the grip of a cartridge or a controller, edge to edge"""
    ph = (V * H + 6) / 48 % 1                                      # each: a lit top, a face, a shadow
    face = 12 - 6.5 * ph + 7 * np.exp(-((ph - .05) / .035) ** 2) - 15 * np.exp(-((ph - .93) / .05) ** 2)
    far = smooth(.10, .50, np.abs(U - .5))                         # quieter behind the card and the words
    k = 6 + (face - 6) * (.30 + .70 * far) + 3 * (1 - V)
    grain = gaussian_filter(np.random.default_rng(3).standard_normal((H, W)), .9)
    save("Ridges", up(k + 1.2 * grain))


def grooves():
    """A disc, as large as the screen, its light turning with it"""
    dx, dy = X - .5 * W, Y - .41 * H
    r, a = np.hypot(dx, dy), np.arctan2(dy, dx)
    fan = np.abs(np.cos(a * 1.0 - .55)) ** 9 + .55 * np.abs(np.cos(a - 1.95)) ** 16
    band = gaussian_filter(np.random.default_rng(9).standard_normal(1000), 2.2)[np.clip(r.astype(int), 0, 999)]
    fine = np.sin(r * 2 * np.pi / 5.0)
    k = 5 + 25 * fan * smooth(120, 420, r) + (1.6 + 4.2 * fan) * fine * .55 + 5 * band * (.5 + fan)
    for ring in (300, 455, 610):
        k -= 8 * np.exp(-((r - ring) / 2.0) ** 2); k += 6 * np.exp(-((r - ring - 4) / 1.4) ** 2)
    im = up(k)
    im += np.stack([np.cos(a * 2 + 1.0), np.cos(a * 2 + 3.0), np.cos(a * 2 + 5.0)], -1) * (4.5 * fan * smooth(200, 460, r))[..., None]
    save("Grooves", im)


# ---- squares: on a grid of 8 (or 4), as the pixel themes' letters are --------------
def squares(n, seed, dens, lv, bright=()):
    """Squares of n pixels, each there or not by `dens` and lit by `lv` at its middle"""
    r = np.random.default_rng(seed)
    gh, gw = H // n, W // n
    gy, gx = np.mgrid[0:gh, 0:gw]
    u, v = (gx + .5) / gw, (gy + .5) / gh
    on = r.random((gh, gw)) < dens(u, v)
    c = up(lv(u, v) * r.uniform(.45, 1, (gh, gw))) * on[..., None] + up(np.full((gh, gw), 1.0)) * (~on)[..., None]
    for color, much, k in bright:                                       # a few in the logo's own colors, quiet
        hit = on & (r.random((gh, gw)) < much)
        c[hit] = BG * (1 - k) + rgb(color) * k
    return np.repeat(np.repeat(c, n, 0), n, 1)


def corner(u, v):
    return np.minimum(np.hypot(u - 0, (v - 1) * .8), np.hypot(u - 1, (v - 0) * .8))


def psave(name, im):
    Image.fromarray(im.clip(0, 255).round().astype("uint8")).save(os.path.join(OUT, name + ".png"), optimize=True)


def scatter():
    """Two corners coming apart, as a name does"""
    dens = lambda u, v: smooth(.56, .04, corner(u, v)) ** 1.7
    psave("Scatter", squares(16, 4, dens, lambda u, v: 8 + 20 * smooth(.55, .0, corner(u, v)),
                             (("39c5d6", .035, .42), ("ff7a2f", .03, .42))))


def grid():
    """The sheet its letters are drawn on"""
    far = np.hypot((U - .5) / .62, (V - .42) / .62)
    k = 2 + 5 * smooth(1.25, .2, far)
    gx, gy = X % 32, Y % 32
    line = ((gx < 1) | (gy < 1)) * 7.0
    dot = ((gx < 3) | (gx > 30)) & ((gy < 3) | (gy > 30))
    k = k + (line + dot * 15.0) * (.25 + .75 * smooth(.25, 1.1, far))
    psave("Grid", up(k))


def drift():
    """Big squares, loose, above the name and below it"""
    def dens(u, v):
        return .62 * smooth(.20, .0, v + .10 * np.sin(u * 5)) + .62 * smooth(.76, 1.0, v + .07 * np.sin(u * 4 + 2))
    im = squares(32, 11, dens, lambda u, v: np.full_like(u, 15.0), (("39c5d6", .04, .34), ("ff7a2f", .03, .34), ("f4ead5", .03, .26)))
    edge = ((X % 32 < 2) | (Y % 32 < 2))[..., None]                      # each with the lit edge of a tile
    psave("Drift", np.where(edge & (im.sum(-1, keepdims=True) > 66), im * 1.28, im))


def tube():
    """A television's tube, on, with nothing on it, edge to edge: its phosphors, the
    lines the beam draws and the curve of its glass"""
    cx, cy = (X - W / 2) / (W / 2), (Y - H / 2) / (H / 2)
    r2 = cx ** 2 + cy ** 2
    sy = cy * (1 + .036 * cx ** 2)                                  # where each line goes, on curved glass
    lines = 184
    ph = (sy * .5 + .5) * lines
    beam = np.exp(-(((ph % 1) - .5) / .27) ** 2)
    # dark grey, as black is on a lit tube, brighter in the middle
    lum = 44 + 40 * np.exp(-r2 * .95) + 3.5 * np.sin(ph * .11 + 1.2)
    # red, green and blue, 3 to a dot, each dot half a step below the last
    col = X.astype(int) % 6
    slot = ((Y.astype(int) + (X.astype(int) // 6 % 2) * 4) % 8) >= 7
    mask = np.stack([np.isin(col, (0, 1)), np.isin(col, (2, 3)), np.isin(col, (4, 5))], -1).astype(float)
    mask = (.30 + 1.45 * mask) * np.where(slot, .55, 1)[..., None]
    lit = (lum * (.30 + .95 * beam))[..., None] * mask * np.array([.86, .96, 1.14])
    glow = np.stack([gaussian_filter(lit[..., k], 10) for k in range(3)], -1)      # it spreads in the glass
    im = (lit * .80 + glow * .42) * (1 - .50 * smooth(.6, 2.0, r2))[..., None]
    # a faint, soft light along the top of the glass, and nothing else in it
    sheen = np.exp(-((cy + .98 + .16 * cx ** 2) / .30) ** 2)
    im += (sheen * 8)[..., None] * np.array([.90, .97, 1.12])
    edge = np.minimum(1 - np.abs(cx) ** 6 * .35, 1 - np.abs(cy) ** 6 * .35)         # the glass turning away
    save("Tube", im * edge[..., None])


def tube_glow():
    """Tube without its lines and dots: the same lit glass, for a screen that
    has them over it already (a CRT filter), or for who wants it plain"""
    cx, cy = (X - W / 2) / (W / 2), (Y - H / 2) / (H / 2)
    r2 = cx ** 2 + cy ** 2
    lum = (44 + 40 * np.exp(-r2 * .95)) * .82 * (1 - .50 * smooth(.6, 2.0, r2))
    im = lum[..., None] * np.array([.86, .96, 1.14])
    sheen = np.exp(-((cy + .98 + .16 * cx ** 2) / .30) ** 2)
    im += (sheen * 8)[..., None] * np.array([.90, .97, 1.12])
    edge = np.minimum(1 - np.abs(cx) ** 6 * .35, 1 - np.abs(cy) ** 6 * .35)
    im *= edge[..., None]
    im += np.random.default_rng(8).uniform(-.9, .9, (H, W))[..., None]              # no bands in the dark
    save("Tube Glow", im)


def frames():
    """Frames inside frames, from the edges of the screen in, their corners in steps"""
    k = np.full((PH, PW), 17.0)
    for i in range(1, 7):
        n = 7 * i + i * (i - 1) // 2
        hw, hh = PW // 2 - n, PH // 2 - n
        px, py = np.abs(PX + .5 - PW / 2), np.abs(PY + .5 - PH / 2)

        def inside(g):
            m = (px < hw - g) & (py < hh - g)
            for s_ in range(1, 5):
                m &= ~((px > hw - g - s_ * 2) & (py > hh - g - (5 - s_) * 2))
            return m

        k[inside(0)] = 24 - 2.7 * i
        k[inside(1)] = 17 - 2.5 * i
    psave("Frames", np.repeat(np.repeat(up(k), 4, 0), 4, 1))


def dither():
    """Four darks and nothing between them but squares"""
    v, u = PY / PH, PX / PW
    t = .66 * smooth(.30, 1.05, v + .10 * np.cos((u - .5) * 6.3)) + .42 * smooth(.30, -.1, v) * smooth(.15, .6, np.abs(u - .5))
    lv = np.floor(np.clip(t, 0, .999) * 4 + BAYER[PY % 4, PX % 4])
    psave("Dither", np.repeat(np.repeat(up(2 + 6.5 * lv), 4, 0), 4, 1))


PW, PH = W // 4, H // 4
PY, PX = np.mgrid[0:PH, 0:PW]
BAYER = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) / 16.0

# ---- retro: the same quiet, in big pixels ---------------------------------------
def big(k, tint=None, more=1.5):
    im = up(np.asarray(k, float) * more)
    if tint is not None:
        im += tint
    return np.repeat(np.repeat(im, 4, 0), 4, 1)


def bricks():
    bw, bh = 24, 12
    row = PY // bh
    sx = PX + (row % 2) * (bw // 2)
    r = np.random.default_rng(3).uniform(0, 1, (40, 40))[row % 40, (sx // bw) % 40]
    x, y = sx % bw, PY % bh
    k = 7.5 + 4.5 * (r > .55) + 3 * (r > .86)
    k = np.where((y == 1) | (x == 1), k + 4, k)
    k = np.where((y == bh - 1) | (x == bw - 1), k - 4, k)
    k = np.where((y == 0) | (x == 0), -3, k)
    k = np.where((r > .45) & (r < .6) & (x > 6) & (x < 11) & (y > 4) & (y < 8), k - 2.5, k)      # worn ones
    f = smooth(.95, .12, np.hypot((PX / PW - .5) / .9, (PY / PH - .30) / .95))
    f = np.floor(f * 6 + BAYER[PY % 4, PX % 4]) / 6
    psave("Bricks", big(k * (.30 + .85 * f), more=1.2))


def warp():
    """Squares inside squares, going away behind the name"""
    d = np.maximum(np.abs(PX + .5 - 128), np.abs(PY + .5 - 84) / .74)
    t = np.log(np.maximum(d, 6) / 6) * 3.4
    n, f = np.floor(t), t % 1
    k = 1 + 6.5 * smooth(.2, 1, f) * (n % 2) + np.where(f < .055 + .012 * n, 8.0, 0)
    k = np.floor(k * 1.3 + BAYER[PY % 4, PX % 4]) / 1.3
    psave("Warp", big(k * smooth(0, 26, d), more=1.15))


ALL = {"echo": echo, "fold": fold, "paper": paper, "studio": studio, "silk": silk, "ridges": ridges, "grooves": grooves,
       "scatter": scatter, "grid": grid, "drift": drift, "tube": tube, "tubeglow": tube_glow, "frames": frames, "dither": dither,
       "bricks": bricks, "warp": warp}
if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    for n in sys.argv[1:] or ALL:
        ALL[n]()
