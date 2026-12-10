/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: which overlays fit a console's picture, and where - see ovlfit.h */
#include "ovlfit.h"

#include <stdlib.h>
#include <string.h>

#define OVL_OVER_INSET 8
#define OVL_OVER_PCT   10
#define OVL_GRID_PCT   4
#define OVL_GRID_STEP  8

static const struct { const char *tag; int w, h; double aspect; } SCREENS[] = {
	{ "GB",   160, 144, 10.0 / 9.0 },
	{ "GBC",  160, 144, 10.0 / 9.0 },
	{ "GBA",  240, 160, 3.0 / 2.0 },
	{ "GG",   160, 144, 10.0 / 9.0 },
	{ "NGP",  160, 152, 160.0 / 152.0 },
	{ "NGPC", 160, 152, 160.0 / 152.0 },
	/* PICO-8, which draws itself, always at a whole multiple (768x768 on the
	 * Brick) whatever the Display Mode (res/pico8) */
	{ "PICO8", 128, 128, 1.0 },
};

bool ovl_game_rect(const char *tag, ovl_mode mode, int W, int H, ovl_rect *r)
{
	size_t i;

	for (i = 0; i < sizeof SCREENS / sizeof SCREENS[0]; i++) {
		int w = SCREENS[i].w, h = SCREENS[i].h, f;
		double asp = SCREENS[i].aspect;

		if (strcmp(SCREENS[i].tag, tag)) continue;
		if (mode == OVL_INTEGER || !strcmp(tag, "PICO8")) {
			f = W / w < H / h ? W / w : H / h;
			if (f < 1) f = 1;
			r->w = w * f; r->h = h * f;
		} else if (mode == OVL_ASPECT) {
			if ((double)W / asp <= (double)H) { r->w = W; r->h = (int)((double)W / asp + 0.5); }
			else                              { r->w = (int)((double)H * asp + 0.5); r->h = H; }
		} else {
			r->w = W; r->h = H;
		}
		r->x = (W - r->w) / 2;
		r->y = (H - r->h) / 2;
		return true;
	}
	return false;
}

static const uint32_t *row_of(const uint32_t *px, size_t pitch, int y)
{
	return (const uint32_t *)((const uint8_t *)px + (size_t)y * pitch);
}

/* A pixel's colour times its alpha, and its alpha: what it adds over a game */
static void premul(uint32_t p, int out[4])
{
	unsigned a = p >> 24;

	out[0] = (int)(((p >> 16) & 255) * a / 255);
	out[1] = (int)(((p >> 8) & 255) * a / 255);
	out[2] = (int)((p & 255) * a / 255);
	out[3] = (int)a;
}

static bool differs(uint32_t p, uint32_t q)
{
	int a[4], b[4], k;

	premul(p, a);
	premul(q, b);
	for (k = 0; k < 4; k++)
		if (abs(a[k] - b[k]) >= OVL_GRID_STEP) return true;
	return false;
}

bool ovl_measure(const uint32_t *px, int w, int h, size_t pitch, int W, int H,
                 ovl_rect *win, ovl_kind *kind)
{
	int x, y, x0 = w, y0 = h, x1 = -1, y1 = -1, pass;

	win->x = win->y = win->w = win->h = 0;
	if (kind) *kind = OVL_FRAME;
	if (!px || w <= 0 || h <= 0) return false;
	for (pass = 0; pass < 2 && x1 < 0; pass++) {
		unsigned lim = pass ? 200 : 128;

		for (y = 0; y < h; y++) {
			const uint32_t *row = row_of(px, pitch, y);

			for (x = 0; x < w; x++)
				if ((row[x] >> 24) < lim) {
					if (x < x0) x0 = x;
					if (x > x1) x1 = x;
					if (y < y0) y0 = y;
					if (y > y1) y1 = y;
				}
		}
	}
	if (x1 < x0 || y1 < y0) return false;
	if (kind) {
		long inside = 0, drawn = 0, edges = 0;
		int ix = OVL_OVER_INSET * w / W, iy = OVL_OVER_INSET * h / H;

		/* one short of the far edge, for the neighbour beside and below */
		for (y = y0 + iy; y < y1 - iy; y++) {
			const uint32_t *row = row_of(px, pitch, y), *next = row_of(px, pitch, y + 1);

			for (x = x0 + ix; x < x1 - ix; x++) {
				inside++;
				if ((row[x] >> 24) >= 16) drawn++;
				if (differs(row[x], row[x + 1]) || differs(row[x], next[x])) edges++;
			}
		}
		/* A pattern first, however little of the window it covers: a thin
		 * line every 12 px or a dot every 5 is a grid, faint or not */
		if (inside > 0 && edges * 100 >= inside * OVL_GRID_PCT) *kind = OVL_GRID;
		else if (inside > 0 && drawn * 100 >= inside * OVL_OVER_PCT) *kind = OVL_TINT;
	}
	win->x = x0 * W / w;
	win->y = y0 * H / h;
	win->w = (x1 + 1) * W / w - win->x;
	win->h = (y1 + 1) * H / h - win->y;
	return win->w > 0 && win->h > 0;
}

bool ovl_place(ovl_rect g, ovl_rect win, int W, int H, bool movable, int *dx, int *dy)
{
	int d[4], k;
	bool centred = true;

	if (dx) *dx = 0;
	if (dy) *dy = 0;
	d[0] = win.x - g.x;
	d[1] = win.y - g.y;
	d[2] = (g.x + g.w) - (win.x + win.w);
	d[3] = (g.y + g.h) - (win.y + win.h);
	for (k = 0; k < 4; k++)
		if (d[k] < -OVL_TOL || d[k] > OVL_TOL) centred = false;
	if (centred) return true;
	if (!movable) return false;
	/* Off centre: the same size, the edges' errors summed */
	if (abs(win.w - g.w) > 2 * OVL_TOL || abs(win.h - g.h) > 2 * OVL_TOL) return false;
	/* An axis the picture already fills can't move (Diatom keeps it there) */
	if ((g.w >= W && abs(d[0] - d[2]) > 2 * OVL_TOL) ||
	    (g.h >= H && abs(d[1] - d[3]) > 2 * OVL_TOL))
		return false;
	if (dx) *dx = (win.x + win.w / 2) - (g.x + g.w / 2);
	if (dy) *dy = (win.y + win.h / 2) - (g.y + g.h / 2);
	return true;
}
