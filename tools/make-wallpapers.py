#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# ChaOS: its own wallpapers (Appearance > Wallpaper), drawn here from nothing
# but this script into res/wallpapers; the same each time.
#
# They are parts of the themes, not pictures (the maintainer, 2027-01-02: "more
# subtle, and look like they are just design elements of the themes"): each is
# made of what its theme is made of - the card's own outline, a cartridge's
# ridges, a disc's grooves, the pixels a name scatters into - in the launcher's
# background color and a few steps lighter, with what there is to see beside the
# card and nothing behind the words. Cut Paper, which he kept, is the one in color.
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


CARD = (512, 314, 243, 307, 22)          # Plain Jane's and Pixel Cards' card, as the shelf draws it


# ---- Plain Jane: its card, and flat sheets -----------------------------------
def echo():
    """The card's own shape, again and again behind it, each a sheet lower"""
    k = np.full((H, W), 1.0)
    for i in range(7, 0, -1):
        g = 30 * i + 5.5 * i * i
        d = box(CARD[0], CARD[1], CARD[2] + g, CARD[3] + g, CARD[4] + g * .55)
        k -= 5.5 * smooth(26, -2, d - 3) * (d > 0) * .55              # the shadow it throws
        k = k * (1 - step(d)) + (21 - 2.7 * i) * step(d)
        k += 5 * np.exp(-((d + 1.2) / 1.1) ** 2) * (1 - V * .7)          # its lit edge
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


# ---- Fancy Pants: the room its consoles are photographed in --------------------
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


# ---- Physical Media: what it is molded from -----------------------------------
def ridges():
    """The grip at a cartridge's sides"""
    k = 7 + 4 * (1 - V)
    for side in (0, 1):
        x = U if side == 0 else 1 - U
        inside = smooth(.2085, .2065, x)
        ph = (V * H - 20) / 74 % 1                                     # each ridge: a lit top, a face, a shadow
        face = 13 - 7 * ph + 8 * np.exp(-((ph - .035) / .022) ** 2) - 17 * np.exp(-((ph - .945) / .035) ** 2)
        k = k * (1 - inside) + face * inside
        k -= 12 * np.exp(-((x - .2115) / .0030) ** 2)
        k += 7 * np.exp(-((x - .2165) / .0016) ** 2)
    grain = gaussian_filter(np.random.default_rng(3).standard_normal((H, W)), .9)
    save("Ridges", up(k + 1.5 * grain))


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


# ---- the pixel themes: on a grid of 8 (Pixel Burst 4), as their letters are -----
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
    """A television's tube, on, with nothing on it: its phosphor stripes, the
    lines the beam draws, the curve of its glass and the room in it, and the
    bezel with the screen's own light along its inside edge"""
    cx, cy = (X - W / 2) / (W / 2), (Y - H / 2) / (H / 2)
    # the glass: its edges bowed out, its corners round
    hw, hh, rad = W / 2 - 40, H / 2 - 36, 66
    bow = lambda a: 13 * (1 - np.clip(a, -1, 1) ** 2)
    px, py = np.abs(X - W / 2) - bow(cy), np.abs(Y - H / 2) - bow(cx)
    qx, qy = px - hw + 13 + rad, py - hh + 13 + rad
    d = np.hypot(np.maximum(qx, 0), np.maximum(qy, 0)) + np.minimum(np.maximum(qx, qy), 0) - rad
    on = step(d, 1.0)
    # the picture's place on it, a little curved: where each line of the beam goes
    r2 = cx ** 2 + cy ** 2
    sx, sy = cx * (1 + .028 * cy ** 2), cy * (1 + .036 * cx ** 2)
    lines = 176
    ph = (sy * .5 + .5) * lines
    beam = np.exp(-(((ph % 1) - .5) / .27) ** 2)
    # dark grey, as black is on a lit tube, brighter in the middle and where the beam turns
    lum = 42 + 38 * np.exp(-r2 * .95) + 3.5 * np.sin(ph * .11 + 1.2) + 9 * np.exp(-((sy - .93) / .07) ** 2)
    # the phosphors: red, green and blue, 3 to a dot, each dot half a step below the last
    col = X.astype(int) % 6
    slot = ((Y.astype(int) + (X.astype(int) // 6 % 2) * 4) % 8) >= 7
    mask = np.stack([np.isin(col, (0, 1)), np.isin(col, (2, 3)), np.isin(col, (4, 5))], -1).astype(float)
    mask = .30 + 1.45 * mask
    mask = mask * np.where(slot, .55, 1)[..., None]
    lit = (lum * (.30 + .95 * beam))[..., None] * mask * np.array([.86, .96, 1.14])
    glow = np.stack([gaussian_filter(lit[..., k] * on, 10) for k in range(3)], -1)          # it spreads in the glass
    im = lit * .80 + glow * .42
    im *= (1 - .62 * smooth(.55, 1.95, r2))[..., None]
    # the room, in the glass: a window, curved as the glass is, and a soft sweep of light
    wx, wy = cx + .62 + .10 * cy ** 2, cy + .60 + .10 * cx ** 2
    pane = smooth(.17, .135, np.abs(wx)) * smooth(.185, .15, np.abs(wy))
    pane *= 1 - .85 * smooth(.016, .008, np.abs(wx)) - .0
    pane *= 1 - .85 * smooth(.018, .010, np.abs(wy + .02))
    sheen = np.exp(-((cy + .96 + .16 * cx ** 2) / .30) ** 2)
    im += (gaussian_filter(pane, 2.6) * 17 + sheen * 11)[..., None] * np.array([.90, .97, 1.12])
    im *= (.35 + .65 * smooth(0, 15, -d))[..., None]                 # it falls away at its edge
    # the bezel: dark plastic with a grain, a lip round the glass that the screen lights
    grain = gaussian_filter(np.random.default_rng(6).standard_normal((H, W)), .8)
    bz = 15 + 5 * (1 - V) + 1.7 * grain
    lip = smooth(25, 2, d)
    bz = bz * (1 - .55 * lip)
    near_ = np.stack([gaussian_filter((im * on[..., None])[..., k], 17) for k in range(3)], -1)
    bezel = np.repeat(bz[..., None], 3, -1) * np.array([.95, .97, 1.08]) + near_ * (1.15 * lip)[..., None]
    bezel += (8 * np.exp(-((d - 25) / 1.5) ** 2) * (1.15 - V))[..., None]      # where the lip begins
    bezel *= (1 - .75 * np.exp(-((d - 1.5) / 2.2) ** 2))[..., None]            # the gap at the glass
    save("Tube", im * on[..., None] + bezel * (1 - on[..., None]))


def notch(d4, n):
    """Pixel Burst's frame, its corners cut in steps, n squares further out"""
    hw, hh = 62 + n, 78 + n
    px, py = np.abs(PX + .5 - 128), np.abs(PY + .5 - 78.5)
    inside = (px < hw) & (py < hh)
    for s in range(1, 4):
        inside &= ~((px > hw - s * 2) & (py > hh - (4 - s) * 2))
    return inside


def frames():
    """Its card's frame, out to the edges"""
    k = np.full((PH, PW), 1.0)
    for i in range(6, 0, -1):
        n = 9 * i + i * i
        out_, in_ = notch(None, n), notch(None, n - 2)
        k[out_] = 25 - 3.0 * i
        k[in_] = 13 - 1.7 * i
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


def line(seed, base, amp, octaves=6):
    r = np.random.default_rng(seed)
    x = np.arange(PW) / PW
    y = sum(np.sin(x * 2 * np.pi * (.5 + .7 * i) + r.uniform(0, 6.28)) * amp / (1 + i) ** 1.15 for i in range(octaves))
    return np.round((base + y) * PH)[None, :]


def stars(k, seed, n, top=.6):
    r = np.random.default_rng(seed)
    for _ in range(n):
        y, x = int(r.uniform(0, top) * PH), int(r.integers(0, PW))
        k[y, x] += r.choice([7, 13, 24], p=[.5, .35, .15])
        if r.random() < .05 and 1 < x < PW - 2 and 1 < y:
            for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)):
                k[y + dy, x + dx] += 8
    return k


def foothills():
    k = 1 + np.floor(9 * smooth(.0, .72, PY / PH) + BAYER[PY % 4, PX % 4]) * 1.1
    k = stars(k, 5, 120, .5)
    d = np.hypot(PX - 224, PY - 27)
    k = np.where(d < 13, 24, k)
    k = np.where((d < 13) & (np.hypot(PX - 219, PY - 24) < 12), 11, k)
    for seed, base, amp, lv in ((61, .52, .075, 13.5), (64, .65, .050, 9.5), (67, .76, .040, 5.5), (70, .87, .028, 2)):
        y = line(seed, base, amp)
        m = PY >= y
        k = np.where(m, lv, k)
        k = np.where(m & (PY < y + 1), lv + 4, k)
        k = np.where(m & (PY > y + 3) & ((PX * 5 + PY * 3) % 17 < 2), lv - 1.6, k)
    psave("Foothills", big(k))


def skyline():
    k = 1 + np.floor(8 * smooth(.05, .80, PY / PH) + BAYER[PY % 4, PX % 4]) * 1.15
    k = stars(k, 8, 90, .42)
    warm = np.zeros((PH, PW, 3))
    for seed, lo, hi, w0, w1, lv in ((2, .40, .58, 9, 17, 12.5), (5, .54, .74, 12, 22, 7.5), (11, .70, .86, 16, 30, 2.5)):
        q = np.random.default_rng(seed)
        x = -5
        while x < PW:
            w = int(q.integers(w0, w1))
            mid = np.exp(-(((x + w / 2) / PW - .5) / .22) ** 2)
            top = int(PH * (q.uniform(lo, hi) + .10 * mid))
            a, b = max(x, 0), min(x + w, PW)
            k[top:, a:b] = lv
            k[top, a:b] = lv + 5
            for wy in range(top + 4, PH, 5):
                for wx in range(x + 3, x + w - 3, 4):
                    lit = q.random() < .13
                    if lit and 0 <= wx < PW - 1 and not (.36 < wx / PW < .64 and wy / PH > .84):
                        warm[wy:wy + 2, wx:wx + 2] = np.array([52, 32, 4]) * q.uniform(.6, 1.15)
            x += w + int(q.integers(0, 2))
    psave("Skyline", big(k, np.repeat(np.repeat(warm, 1, 0), 1, 1)))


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


ICONS = {          # things found in games, and none of any one game's
    "heart": ["..oo.oo..", ".oxxoxxo.", "oxwxxxxxo", "oxxxxxxxo", ".oxxxxxo.", "..oxxxo..", "...oxo...", "....o...."],
    "key": ["..ooo....", ".oxxxo...", ".oxoxo...", ".oxxxo...", "..oxo....", "..oxo....", "..oxxo...", "..oxo....", "..oxxo...", "...oo...."],
    "potion": ["...ooo...", "...oxo...", "...oxo...", "..oxxxo..", ".oxxxxxo.", "oxwxxxxxo", "oxxxxxxxo", "oxxxxxxxo", ".ooooooo."],
    "sword": ["........oo", ".......oxo", "......oxo.", ".....oxo..", "....oxo...", "oo.oxo....", ".oxxo.....", "..oxo.....", ".oxoxo....", "oxo.oo....", "oo........"],
    "gem": ["..ooooo..", ".oxwxxxo.", "oxwxxxxxo", "ooooooooo", ".oxxxxxo.", "..oxxxo..", "...oxo...", "....o...."],
    "coin": ["..oooo..", ".oxxxxo.", "oxwxxoxo", "oxwxxoxo", "oxwxxoxo", "oxwxxoxo", ".oxxxxo.", "..oooo.."],
    "disk": ["oooooooo.", "oxoooxoxo", "oxoooxoxo", "oxxxxxxxo", "oxwwwwwxo", "oxwwwwwxo", "oxwwwwwxo", "ooooooooo"],
    "chest": [".ooooooo.", "oxxxxxxxo", "oxxxxxxxo", "ooooooooo", "oxxowoxxo", "oxxoooxxo", "oxxxxxxxo", "ooooooooo"],
}


def loot():
    k = np.full((PH, PW), 1.5)
    names = list(ICONS)
    step = 26
    for row in range(-1, 9):
        for col in range(-1, 11):
            art = ICONS[names[(col * 3 + row * 5) % len(names)]]
            cx, cy = col * step + (step // 2 if row % 2 else 0) + 11, int(row * step * .86) + 10
            fade = .38 + .62 * smooth(.14, .42, abs(cx / PW - .5))
            for j, ln in enumerate(art):
                for i, ch in enumerate(ln):
                    y, x = cy + j - len(art) // 2, cx + i - len(ln) // 2
                    if ch != "." and 0 <= y < PH and 0 <= x < PW:
                        k[y, x] = 1.5 + {"o": 7, "x": 13, "w": 23}[ch] * fade
    psave("Loot", big(k))


def warp():
    """Squares inside squares, going away behind the name"""
    d = np.maximum(np.abs(PX + .5 - 128), np.abs(PY + .5 - 84) / .74)
    t = np.log(np.maximum(d, 6) / 6) * 3.4
    n, f = np.floor(t), t % 1
    k = 1 + 6.5 * smooth(.2, 1, f) * (n % 2) + np.where(f < .055 + .012 * n, 8.0, 0)
    k = np.floor(k * 1.3 + BAYER[PY % 4, PX % 4]) / 1.3
    psave("Warp", big(k * smooth(0, 26, d), more=1.15))


ALL = {"echo": echo, "fold": fold, "paper": paper, "studio": studio, "silk": silk, "ridges": ridges, "grooves": grooves,
       "scatter": scatter, "grid": grid, "drift": drift, "tube": tube, "frames": frames, "dither": dither,
       "foothills": foothills, "skyline": skyline, "bricks": bricks, "loot": loot, "warp": warp}
if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    for n in sys.argv[1:] or ALL:
        ALL[n]()
