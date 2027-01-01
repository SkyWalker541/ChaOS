/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: Glass's pieces (src/glass.h), run with the sanitizers on. What it is
 * for: a plastic the card remembers by a name that changed would turn the look
 * off after an update, and words on a clear one could be lost over a white
 * game. A Master System's red was, on the chosen row (2027-01-01). */
#include "glass.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int bad;
static void ck(int ok, const char *what) { if (!ok) { printf("glass-check: FAILED: %s\n", what); bad++; } }

static double lin(double c) { return c <= .03928 ? c / 12.92 : pow((c + .055) / 1.055, 2.4); }
static double lum(double r, double g, double b) { return .2126 * lin(r) + .7152 * lin(g) + .0722 * lin(b); }
static double ratio(double a, double b) { return a > b ? (a + .05) / (b + .05) : (b + .05) / (a + .05); }

/* a pixel of it over a grey */
static double seen(uint32_t p, double under)
{
	double a = (p >> 24) / 255.0;

	return lum((p >> 16 & 255) / 255.0 * a + under * (1 - a), (p >> 8 & 255) / 255.0 * a + under * (1 - a),
	           (p & 255) / 255.0 * a + under * (1 - a));
}

static uint32_t *piece(int w, int h, int r, int mat, int pill)
{
	/* exactly its size: a byte past it is caught */
	uint32_t *p = malloc((size_t)(w + GLASS_PAD * 2) * (size_t)(h + GLASS_PAD * 2) * sizeof *p);

	if (pill > 3) glass_pill_px(p, w, h, mat, pill == 5);
	else if (pill == 3) glass_panel_px(p, w, h, mat);
	else if (pill) glass_pill(p, w, h, r, mat, pill == 2);
	else glass_panel(p, w, h, r, mat);
	return p;
}

int main(void)
{
	static const char *const NAMES[GLASS_COUNT] = { "off", "purple", "smoke", "ice", "crt", "clear" };
	static const int SIZES[][3] = { { 972, 710, 22 }, { 1008, 752, 20 }, { 260, 160, 28 }, { 16, 16, 28 }, { 8, 8, 2 }, { 640, 40, 20 }, { 9, 300, 30 }, { 12, 1000, 4 } };
	const double text = lum(237 / 255.0, 237 / 255.0, 242 / 255.0), dim = lum(148 / 255.0, 153 / 255.0, 172 / 255.0);
	int i, k;
	unsigned c;

	for (i = 0; i < GLASS_COUNT; i++) {
		ck(!strcmp(GLASS[i].id, NAMES[i]), "the names cards have saved stay as they are");
		ck(glass_index(NAMES[i]) == i, "and each is found by its own");
	}
	ck(glass_index("nothing") == GLASS_OFF && glass_index("") == GLASS_OFF && glass_index(NULL) == GLASS_OFF, "one not known is Off");
	for (i = 1; i < GLASS_COUNT; i++) {
		for (k = 0; k < (int)(sizeof SIZES / sizeof *SIZES); k++) {
			const int w = SIZES[k][0], h = SIZES[k][1], W = w + GLASS_PAD * 2;
			int kind;

			for (kind = 0; kind < 6; kind++) {      /* and Pixel Burst's three */
				uint32_t *p = piece(w, h, SIZES[k][2], i, kind), *q = piece(w, h, SIZES[k][2], i, kind);

				ck(!memcmp(p, q, (size_t)W * (size_t)(h + GLASS_PAD * 2) * sizeof *p), "the same each time it is painted");
				ck(p[0] >> 24 == 0, "its shadow is gone by the piece's corner");
				free(p);
				free(q);
			}
		}
		for (k = 0; k < 4; k += 3) {
			/* a menu, and Pixel Burst's: what is behind it is the blurred game, 90 of 255 darker
			 * (gm_backdrop), and white at the worst */
			uint32_t *p = piece(972, 710, 22, i, k);
			uint32_t mid = p[(long)(GLASS_PAD + 500) * (972 + GLASS_PAD * 2) + GLASS_PAD + 500];
			double white = seen(mid, 165 / 255.0), black = seen(mid, 0);

			ck(ratio(text, white) >= 4.5 && ratio(text, black) >= 4.5, "a menu's words read on it, over white and over black");
			ck(ratio(dim, white) >= 2.4, "and its quieter ones");
			printf("  %-14s %s words %4.1f over white, %4.1f over black; quiet ones %3.1f\n", GLASS[i].name, k ? "pixel" : "     ", ratio(text, white), ratio(text, black), ratio(dim, white));
			free(p);
		}
	}
	for (i = 1; i < GLASS_COUNT; i++) {      /* Muse's and Lore's pages in it */
		cl_look l;
#define L(v) lum((v >> 16 & 255) / 255.0, (v >> 8 & 255) / 255.0, (v & 255) / 255.0)
		glass_look(i, &l);
		ck(ratio(L(l.ink), L(l.bg)) >= 7 && ratio(L(l.soft), L(l.bg)) >= 4.5 && ratio(L(l.hi_ink), L(l.hi)) >= 4.5 && ratio(L(l.dim), L(l.bg)) >= 2.5,
		   "a book's and a list's words read on its own page");
#undef L
	}
	/* an open book's own: its chosen row's words, a light page's were 2.3 to 1
	 * at the top of it (the separate review, 2027-01-01) */
	for (i = 0; i < CL_LOOKS; i++) {
		const cl_look *l = &CL_LOOK_LIST[i];
		uint32_t *p = piece(972, 400, 18, GLASS_PAGE + i, 0), *q = piece(200, 48, 16, GLASS_PAGE + i, 2);
		const int at[2] = { 8, 24 };
#define L(v) lum((v >> 16 & 255) / 255.0, (v >> 8 & 255) / 255.0, (v & 255) / 255.0)
		for (k = 0; k < 2; k++) {
			const uint32_t a = q[(long)(GLASS_PAD + at[k]) * (200 + GLASS_PAD * 2) + GLASS_PAD + 100];
			const uint32_t b = p[(long)(GLASS_PAD + 200) * (972 + GLASS_PAD * 2) + GLASS_PAD + 486];
			const double f = (a >> 24) / 255.0;
#define MIXED(s) ((a >> s & 255) / 255.0 * f + (b >> s & 255) / 255.0 * (1 - f))
			const double row = lum(MIXED(16), MIXED(8), MIXED(0));

			printf("  %-10s its chosen row %.1f, its page %.1f\n", l->label, ratio(L(l->hi_ink), row), ratio(L(l->ink), lum((b >> 16 & 255) / 255.0, (b >> 8 & 255) / 255.0, (b & 255) / 255.0)));
			ck(ratio(L(l->hi_ink), row) >= 4.5, "an open book's chosen row reads, with its Glass");
			ck(ratio(L(l->soft), lum((b >> 16 & 255) / 255.0, (b >> 8 & 255) / 255.0, (b & 255) / 255.0)) >= 3.5, "and its bars' quiet words");
#undef MIXED
		}
#undef L
		free(p);
		free(q);
	}
	{	/* a coarse picture is two by two, and as light as it was */
		uint32_t px[64];
		int ok = 1;

		for (i = 0; i < 64; i++) px[i] = 0xFF808080u;
		glass_chunky(px, 8, 8);
		for (i = 0; i < 64; i += 2) ok &= px[i] == px[i + 1] && abs((int)(px[i] & 255) - 128) <= 16;
		ck(ok, "what is behind Pixel Burst's");
	}
	for (c = 0; c < 0x1000000u; c += 0x050709u) {
		unsigned k2 = glass_ink(c);

		ck((k2 >> 16) * 299 + (k2 >> 8 & 255) * 587 + (k2 & 255) * 114 >= 150000, "any console's color is light enough on it");
	}
	ck(glass_ink(0xFFFFFF) == 0xFFFFFF && glass_ink(0xFFC24D) == 0xFFC24D, "one light enough already is left alone");
	/* a console's first cover came in over the last console's, at full strength
	 * (the separate review, 2027-01-01) */
	ck(glass_fade(false, false, true, 0) == 0 && glass_fade(true, false, true, 0) == 0, "from the plain color, no old cover is seen");
	ck(glass_fade(false, false, false, 0) == 1 && glass_fade(false, false, false, 1) == 0 && glass_fade(true, false, false, 1) == 1, "one cover gives way to the next");
	ck(glass_fade(true, true, false, 0) == 1 && glass_fade(true, true, false, 1) == 0 && glass_fade(false, true, false, 0) == 0, "and the last to the color");
	printf("glass-check: %s\n", bad ? "FAILED" : "ok");
	return bad != 0;
}
