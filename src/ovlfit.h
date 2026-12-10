/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: which overlays fit a console's picture, and where.
 *
 * An overlay frames one picture: its window - where it is see-through - is the
 * size of the game at one Display Mode. It is offered at a mode whose picture
 * its window matches to within OVL_TOL px on every edge (centred, as before
 * 2.8.8-test), or of the same size anywhere else on the screen, when Diatom
 * then draws the picture in the window (an "offset" overlay: KrutzOtrem's GBA
 * "(20 Y)" designs, 20 px above the middle).
 *
 * And it frames the picture, or lays a tint or a grid over it too: told by
 * what is inside the window, away from its corners (ovl_kind).
 *
 * SDL-free, so tools/ovlfit-check.c can run it on the overlays as shipped;
 * src/main.c reads the PNGs and keeps the answers. */
#ifndef CHAOS_OVLFIT_H
#define CHAOS_OVLFIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define OVL_TOL 4

typedef struct { int x, y, w, h; } ovl_rect;

typedef enum { OVL_INTEGER, OVL_ASPECT, OVL_STRETCH } ovl_mode;

/* Where the console `tag` is drawn at `mode` on a W x H screen, as
 * ChaOS-diatom centres it (its src/scale.c). False for a console with no one
 * picture size (NES, SNES and the rest: every overlay is offered for them). */
bool ovl_game_rect(const char *tag, ovl_mode mode, int W, int H, ovl_rect *r);

/* What an overlay draws: around the picture only (a frame), a plain colour
 * over it (a tint), or a pattern over it (a grid: LCD cells, lines, a
 * screen texture). A grid clashes with every shader, which draws its own
 * pattern; a frame and a tint go with any (the maintainer, 2026-12-06). */
typedef enum { OVL_FRAME, OVL_TINT, OVL_GRID } ovl_kind;

/* An overlay's window in screen pixels, from its pixels (ARGB8888, w x h,
 * `pitch` bytes a row), scaled to a W x H screen: the box round every pixel
 * less than half opaque, or with none, under 200 (KrutzOtrem's DMG Grid
 * designs: a green at alpha 128 over all the window). False with neither.
 * `kind` (may be NULL), looked at 8 px in from the window's edges so a
 * rounded corner doesn't count:
 * - a grid when 4% or more of its pixels differ by 8 or more in a colour or
 *   alpha (premultiplied) from the one beside or below, however little of
 *   it is drawn on (as shipped, every grid 60% or more, a frame none; a
 *   line every 12 px is 16%, a dot every 5 px 12%);
 * - else a tint when 10% or more is at alpha 16 or more (an even or slowly
 *   changing colour; as shipped, frames 3%);
 * - else a frame. A tint with noise in it reads as a grid: the safe way. */
bool ovl_measure(const uint32_t *px, int w, int h, size_t pitch, int W, int H,
                 ovl_rect *win, ovl_kind *kind);

/* Does a window `win` frame the picture `g`? `dx`, `dy` (may be NULL): how far
 * the window's middle is from the picture's, 0, 0 when it frames it centred.
 * `movable`: the picture can be moved (Diatom's; PICO-8 draws itself centred
 * and can't). An axis the picture fills already can't move either. */
bool ovl_place(ovl_rect g, ovl_rect win, int W, int H, bool movable, int *dx, int *dy);

#endif
