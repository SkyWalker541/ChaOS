# Where this art came from

The Physical Media theme's cards (src/cards.h, "media"): each system's
cartridge or disc, recreated by SkyWalker541 to match the original physical
media. They are his own work and ship with ChaOS. This is his second set,
supplied on 2026-12-24 as one picture per system on a plain background; the
first was of 2026-12-12.

`tools/cutmedia.py` cuts each out of its background: a cartridge by its own
outline, a disc by its circle and middle hole. Leftovers at the pictures'
edges (a sliver of shadow, a torn strip, a ragged underside) are trimmed
there and listed in it; nothing inside the art is changed.

`tools/genmediacards.py` frames them as Fancy Pants' consoles are
(`res/cards/fancy/SOURCE.md`): trimmed to their own alpha, the longest side
96% of the 384px frame, wide art cropped to its edges and tall art centred
on a square canvas. The full-size originals are kept outside the
repository, as Fancy Pants' are; run the script on them to frame them again.

Every system in `config/systems.cfg` has its media. A Dreamcast disc (DC)
came with the set and is cut with it, but ChaOS has no Dreamcast shelf yet, so
it isn't here: it goes in with the shelf, under the name systems.cfg gives it.

FAVORITES.png, RECENT.png, LORE.png and MUSE.png are not media: those shelves
aren't systems, so they are Fancy Pants' own cards, copied by the script
(their sources are in `res/cards/fancy/SOURCE.md`).

Console makers' names and marks on the media belong to their makers and
appear here to identify each platform, as on the Fancy Pants consoles.
