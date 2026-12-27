# Where this art came from

The Physical Media theme's cards (src/cards.h, "media"): each system's
cartridge or disc, recreated by SkyWalker541 to match the original physical
media. They are his own work and ship with ChaOS. This is his second set,
supplied on 2026-12-24 as one picture per system on a plain background; the
first was of 2026-12-12.

`tools/cutmedia.py` cuts each out of its background: a cartridge by its own
outline, whatever its shape, a disc by its circle and middle hole. Never by a
straight line: the first try trimmed the tops of the SNES and Master System
cartridges, and he had them put back.

`tools/genmediacards.py` frames them as Fancy Pants' consoles are
(`res/cards/fancy/SOURCE.md`): trimmed to their own alpha, the longest side
96% of the 384px frame, wide art cropped to its edges and tall art centred
on a square canvas. The full-size originals are kept outside the
repository, as Fancy Pants' are; run the script on them to frame them again.

Every system in `config/systems.cfg` has its media. The Dreamcast disc (DC)
came with the set and went in with its shelf, in 2.9.5-test.

FAVORITES.png, RECENT.png, LORE.png and MUSE.png are not media: those shelves
aren't systems, so they are Fancy Pants' own cards, copied by the script
(their sources are in `res/cards/fancy/SOURCE.md`).

Console makers' names and marks on the media belong to their makers and
appear here to identify each platform, as on the Fancy Pants consoles.
