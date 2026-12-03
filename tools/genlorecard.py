#!/usr/bin/env python3
"""Draw Lore's Plain Jane card, res/cards/classic/LORE.png.

Lore is Muse's books, a card of its own beside Muse's (TortOS 2.3.0, Eric,
2026-11-12). Like Muse and Favorites it is not a console, so there is no
photograph to trace and it is generated, the way tools/genmusecard.py draws
Muse's.

THE ACCENT is aged parchment, #D8BB8C, chosen by Eric from the mockups of
2026-11-11. The same value is LORE_ACCENT in src/main.c; change one, change the
other.

ChaOS's card is built on tools/cardstyle.py, the drawn set's own stock, rule
and tracked name, as Muse's is. The mark is TortOS's: a bookmark ribbon with a
V notch and a play triangle KNOCKED OUT of it back to the card stock, for the
same reason Muse's iPod has no strokes: a stroked mark thins to nothing at the
62% a side card is drawn at.

The Fancy Pants card is TortOS's own (res/cards/fancy/LORE.png, 219cc8d: a
book bound in red leather, original work, res/cards/fancy/SOURCE.md).

    tools/genlorecard.py
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cardstyle  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CLASSIC = os.path.join(ROOT, "res", "cards", "classic", "LORE.png")

PARCHMENT = (0xD8, 0xBB, 0x8C)


def mark(d, cx, cy, k, fill, cut):
    """A ribbon with a V notch, and a play triangle punched through it, in
    TortOS's proportions (its genlorecard.py, 200x340 on the 640-wide card)."""
    bw, bh = 200 * k, 340 * k
    x0, y0 = cx - bw / 2, cy - bh / 2
    notch = 70 * k
    d.polygon([(x0, y0), (x0 + bw, y0), (x0 + bw, y0 + bh), (cx, y0 + bh - notch),
               (x0, y0 + bh)], fill=fill)
    t = 78 * k
    ty = y0 + 135 * k
    d.polygon([(cx - t * 0.42, ty - t * 0.62), (cx - t * 0.42, ty + t * 0.62),
               (cx + t * 0.66, ty)], fill=cut)


def classic():
    im = cardstyle.card(PARCHMENT, "LORE", mark)
    im.save(CLASSIC)
    print(CLASSIC, os.path.getsize(CLASSIC), "bytes")


if __name__ == "__main__":
    classic()
