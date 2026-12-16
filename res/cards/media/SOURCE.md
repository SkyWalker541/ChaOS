# Where this art came from

The Physical Media theme's cards (src/cards.h, "media"): each system's
cartridge or disc, recreated by SkyWalker541 to match the original physical
media, and supplied for ChaOS on 2026-12-12 as one PNG per system with a
transparent background. They are his own work and ship with ChaOS.

`tools/genmediacards.py` frames them as Fancy Pants' consoles are
(`res/cards/fancy/SOURCE.md`): trimmed to their own alpha, the longest side
96% of the 384px frame, wide art cropped to its edges and tall art centred
on a square canvas. The full-size originals are kept outside the
repository, as Fancy Pants' are; run the script on them to frame them again.

Every system in `config/systems.cfg` has its media. A Dreamcast disc came
with the set; ChaOS has no Dreamcast shelf, so it isn't framed here.

FAVORITES.png, RECENT.png, LORE.png and MUSE.png are not media: those shelves
aren't systems, so they are Fancy Pants' own cards, copied by the script
(their sources are in `res/cards/fancy/SOURCE.md`).

Console makers' names and marks on the media belong to their makers and
appear here to identify each platform, as on the Fancy Pants consoles.
