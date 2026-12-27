# Where this art came from

Photographs of the console hardware, background removed to transparent alpha
and renamed to the tags in `systems.cfg`. 384x384.

Replaced 2026-09-11 with the SAME photographer's shots of the consoles ALONE.
The previous set included controllers on some machines and not others, which
made the silhouettes disagree down a shelf. These are trimmed to their own
alpha, scaled so the longest side is 96% of the frame, and centred - the old
set ranged from 89% to 98% and read as uneven for that reason rather than any
other. The high-resolution originals they were cut from are kept outside the
repository; `GENESIS.png` is the file that arrived as `MD.png`.

  Author:  Evan Amos
  Source:  Vanamo Online Game Museum / Wikimedia Commons
           https://commons.wikimedia.org/wiki/User:Evan-Amos
  License: Public Domain, released by the author

Public domain carries no attribution requirement. This file records where the
images came from so nobody has to work it out again, not because anything is
owed. Console trade dress belongs to the respective rights holders and appears
here to identify the platform, as it does in the source photographs.

Every image is US-region hardware, which is what the shelf names them after:
NES.png is an NES and not a Famicom, SNES.png a SNES, GENESIS.png a Genesis
Model 2, PCE.png a TurboGrafx-16. They were imported under Japanese short
codes (FC, SFC, MD) that describe the code, not the photograph.

FAVORITES.png is not one of these photographs. Favorites is a shelf rather
than a console, so there is no hardware to photograph and it carries a heart
instead. Since ChaOS 2.7.7 it is a matte red heart on a white studio backdrop,
supplied by SkyWalker541 on 2026-11-23 for this card, generated with Gemini
(`source/favorites-heart.jpg`, kept here; the picture's caption tag is left
out). `tools/genfavrecentphoto.py` cuts it from its backdrop and its shadow
and frames it as above. It replaced the heart rendered by
`tools/genfavfancy.py` (2.7.4 to 2.7.6), which is kept.

## MUSE.png

Not a console: Muse's card, a first-generation iPod (2001) at the set's 3/4
angle, its screen blank, supplied by SkyWalker541 on 2026-12-16 for this card,
a cleaner picture of the same device (`source/muse-ipod.png`, kept here, at the
size it arrived, already cut out). `tools/genmusephoto.py` makes it one solid
piece (the picture's body was faintly see-through in scattered pixels, with
specks outside it), smooths its edge, carries the edge's colours under the
feather so no dark fringe shows, and frames it as above. Physical Media takes
the same card. It replaced the first picture of this kind (from 2026-11-22 to 2.8.15,
supplied 2026-11-22, its menu blanked from the screen; in the repository's
history), which replaced the green iPod nano cut by `tools/genmusecard.py`
from a photograph whose source was never recorded (the rendered player of
`tools/genmusefancy.py` before that; both kept).

## RECENT.png

Not a console: Recently Played's card, a mid-century wall clock, its cream
case round a brushed-steel bezel, a cream dial with a seconds track and a red
second hand, at 10:10. Supplied by SkyWalker541 on 2026-12-12 for this card,
generated with Gemini (`source/recent-clock.jpg`, kept here, at the size it
arrived); `tools/genfavrecentphoto.py` cuts it from its grey wall by the
case's edge, its contact shadow left out, and frames it as above. Physical
Media takes the same card. It replaced the first clock of this kind (2.7.7 to
2.8.14, supplied 2026-11-23, in the repository's history), which replaced the
satin watch with ChaOS on its dial (2.7.3 to 2.7.6, `tools/genrecentwatch.py`,
its dial `source/recent-watch.jpg`), which is kept, as is the rendered alarm
clock before it (`tools/genrecentfancy.py`). Plain Jane keeps its own drawn
clock.

## PS.png

The PlayStation (SCPH-1001, the US model), supplied by SkyWalker541 on
2026-11-14, downloaded from vhv.rs (an aggregator of PNGs:
https://www.vhv.rs/viewpic/hxJhoJw_playstation-1-png-transparent-png/), its
transparency flattened there onto a white and grey checkerboard. It is the photograph from Evan Amos's set on Wikimedia
Commons, released by him into the public domain, as the consoles above are.
The checkerboard was taken off by filling from the edges over near-white,
neutral pixels only - the console's own grey is darker - then trimmed and
scaled as above, longest side 96% of 384.

## PORTS.png

Not a console: Ports' card, a warm grey early-90s all-in-one computer, its CRT
over a base unit with a floppy drive, supplied by SkyWalker541 on 2026-11-21
for this card
(`source/ports-pc.jpg`, kept here). `tools/genportsphoto.py` cuts it from its
white backdrop, cleans and white-balances it toward the set and frames it as
above. It has no maker's name on it. It replaced a rendered arcade stick
(`tools/genportsfancy.py`, kept).

## LORE.png

Original work, made for Lore's card: a closed book bound in red leather,
with headphones pressed into the cover in gold inside an ornate double
border, their ear cups laid out as a tortoise's shell.

## DC.png

The Dreamcast, the same photographer's (Evan Amos, public domain), on pure
white, supplied by SkyWalker541 on 2026-12-24 (`source/dreamcast-console.jpg`,
kept here). `tools/gendreamcast.py` takes away the backdrop and nothing of the
console, white on white, and frames it as above; it draws Plain Jane's card
too.
