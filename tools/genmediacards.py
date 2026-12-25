#!/usr/bin/env python3
"""Frame res/cards/media/, the Physical Media theme's cards: each system's
cartridge or disc, SkyWalker541's own recreations of the original media
(res/cards/media/SOURCE.md), framed as Fancy Pants' consoles are
(res/cards/fancy/SOURCE.md and src/cards.h):

- trimmed to their own alpha;
- scaled so the longest side is 96% of the 384px frame (369px);
- art wider than tall is left cropped to its own edges, so the shelf sees
  its shape; art as tall as wide or taller is centred on a 384x384 canvas,
  whose padding keeps it from growing through the system's name.

The shelves that aren't systems (Favorites, Recently Played, Lore, Muse)
have no media of their own, so they are Fancy Pants' cards, copied.

    python3 tools/genmediacards.py <folder of the maintainer's PNGs>

Pictures on a plain background are cut out first, by tools/cutmedia.py.
The folder holds one PNG per system, named by column 6 of systems.cfg
(GB.png, GENESIS.png...); the full-size originals are kept outside the
repository, as Fancy Pants' are. A system with no file there keeps the file
already in res/cards/media/; one with neither falls back to Plain Jane on
the shelf (src/main.c), so nothing is ever blank.
"""
import os
import shutil
import sys

from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "res", "cards", "media")
FANCY = os.path.join(ROOT, "res", "cards", "fancy")
FRAME = 384
LONG = round(FRAME * 0.96)          # 369, as Fancy Pants' consoles
SHELVES = ("FAVORITES", "RECENT", "LORE", "MUSE")


def systems():
    names = []
    with open(os.path.join(ROOT, "config", "systems.cfg")) as f:
        for line in f:
            p = line.rstrip("\n").split("|")
            if p[0] == "sys" and len(p) > 5:
                names.append(p[5].strip())
    return names


def frame(src):
    im = Image.open(src).convert("RGBA")
    box = im.getchannel("A").point(lambda a: 255 if a > 8 else 0).getbbox()
    if not box:
        raise SystemExit(f"{src}: nothing opaque")
    im = im.crop(box)
    w, h = im.size
    s = LONG / max(w, h)
    nw, nh = max(1, round(w * s)), max(1, round(h * s))
    # premultiplied, so no dark fringe comes in from transparent pixels
    im = im.convert("RGBa").resize((nw, nh), Image.LANCZOS).convert("RGBA")
    # the resize leaves a faint alpha beside a hard edge: specks, not art
    im.putalpha(im.getchannel("A").point(lambda a: 0 if a <= 8 else a))
    if nw > nh:
        return im
    canvas = Image.new("RGBA", (FRAME, FRAME), (0, 0, 0, 0))
    canvas.paste(im, ((FRAME - nw) // 2, (FRAME - nh) // 2))
    return canvas


def main():
    if len(sys.argv) != 2:
        raise SystemExit(__doc__)
    src = sys.argv[1]
    os.makedirs(OUT, exist_ok=True)
    for name in systems():
        p = os.path.join(src, name)
        if os.path.exists(p):
            frame(p).save(os.path.join(OUT, name))
            print("framed", name)
        elif not os.path.exists(os.path.join(OUT, name)):
            print("no media for", name, "- Plain Jane's card is shown")
    for s in SHELVES:
        shutil.copyfile(os.path.join(FANCY, s + ".png"), os.path.join(OUT, s + ".png"))


if __name__ == "__main__":
    main()
