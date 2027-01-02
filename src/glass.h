/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: Glass, an Appearance setting (the maintainer, 2027-01-01): the menus
 * as the see-through plastic handhelds were made of, over a soft picture of
 * what is behind them. Off, nothing here is used and nothing is drawn
 * differently.
 *
 * What is here needs no screen, so tools/glass-check.c can try it: the pieces,
 * painted once and kept as pictures (src/ui.c). There is no shader and nothing
 * is blurred while it moves: the GPU only copies. */
#ifndef CHAOS_GLASS_H
#define CHAOS_GLASS_H

#include <stdbool.h>
#include <stdint.h>

#include "clcolors.h"

typedef struct {
	const char *id, *name;      /* as stored, and as its row says */
	unsigned rgb;               /* the plastic */
	int tint;                   /* how much of it, of 256 */
	int shade;                  /* and of near-black over that, so letters read on any art */
	unsigned line;              /* the thin lines between a page's parts */
	unsigned rim, lit;          /* its edge; the chosen row, this much of it, of 256 */
	int lit_a;
} glass_mat;

enum { GLASS_OFF, GLASS_COUNT = 6 };
/* And past them, glass of an open book's own paper, one for each of
 * CL_LOOK_LIST (Reading Options > Glass): not plastic, and not in Appearance */
#define GLASS_PAGE GLASS_COUNT
#define GLASS_ALL  (GLASS_PAGE + CL_LOOKS)
glass_mat glass_of(int mat);
extern const glass_mat GLASS[GLASS_COUNT];
int glass_index(const char *id);

/* A picture has this much round it for its shadow */
#define GLASS_PAD 20

/* A panel of w by h, `r` its corners, into out: (w + 2 PAD) by (h + 2 PAD),
 * ARGB, not premultiplied */
void glass_panel(uint32_t *out, int w, int h, int r, int mat);
/* A pill of w by h, its ends round or `r`; `lit`, the one a list's chosen row
 * sits on. Every column between its ends is the same, so it can be stretched. */
void glass_pill(uint32_t *out, int w, int h, int r, int mat, bool lit);

/* Pixel Burst's, in squares of this many pixels: cut corners, a cream rim, a
 * dither for the light and a hard shadow */
#define GLASS_CELL 4
void glass_panel_px(uint32_t *out, int w, int h, int mat);
void glass_pill_px(uint32_t *out, int w, int h, int mat, bool lit);
/* And what is behind it: a picture made coarse, two by two, in a few shades */
void glass_chunky(uint32_t *px, int w, int h);

/* Muse's and Lore's colors while it is on, in place of their Colors */
void glass_look(int mat, cl_look *l);

/* A console's color, light enough to read on it: a Master System's red wasn't */
unsigned glass_ink(unsigned rgb);

/* How much of a cover shows, `f` of the way from one ground to the next: the
 * newer of the two kept (`now`) or the one before. `none`: going to the plain
 * color; `was_none`: coming from it, when the one before is an old cover and
 * isn't to be seen. */
float glass_fade(bool now, bool none, bool was_none, float f);

#endif
