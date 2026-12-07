/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: which overlays fit, and where (src/ovlfit.c) - the rules, and every
 * overlay ChaOS ships (res/overlays) measured with them.
 *
 * What it guards (2.8.8-test):
 * - KrutzOtrem's GBA "(20 Y)" designs frame Integer's picture 20 px above the
 *   middle. They were left out, as nothing could move the picture; now they
 *   fit with the picture moved up 20 (Diatom's SETBEZEL dy=, proto=12).
 * - KrutzOtrem's DMG Grid designs have no window under half opaque (a green
 *   at alpha 128 all over it), so they measured as having none at all.
 * - What an overlay draws is told by what is inside its window, rounded
 *   corners not counting: a frame, a tint (a colour over the game, no
 *   pattern) or a grid (STN, PixelPop, LCD Grid, DMG Grid). A grid clashes
 *   with every shader and is never offered with one (the maintainer,
 *   2026-12-06); a frame or a tint goes with any.
 * - Every overlay shipped fits its console at one mode, so none sits in a
 *   folder never offered. */
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL.h>
#include <SDL_image.h>

#include "../src/ovlfit.h"

#define W 1024
#define H 768

static int fails;

static void ck(int cond, const char *what)
{
	if (!cond) { printf("  FAIL %s\n", what); fails++; }
}

static const struct { const char *folder, *tag; } CONSOLES[] = {
	{ "Game Boy", "GB" }, { "Game Boy Color", "GBC" }, { "Game Boy Advance", "GBA" },
	{ "Game Gear", "GG" }, { "Neo Geo Pocket Color", "NGPC" }, { "PICO-8", "PICO8" },
};

static int has(const char *s, const char *t) { return strstr(s, t) != NULL; }

static void rules(void)
{
	ovl_rect g, w;
	int dx, dy;

	printf("the rules:\n");
	ck(ovl_game_rect("GBA", OVL_INTEGER, W, H, &g) && g.w == 960 && g.h == 640 &&
	   g.x == 32 && g.y == 64, "GBA at Integer: 960x640, centred");
	ck(!ovl_game_rect("NES", OVL_INTEGER, W, H, &g), "NES has no one picture size");
	ck(ovl_place(g, (ovl_rect){ 32, 64, 960, 640 }, W, H, true, &dx, &dy) && !dx && !dy,
	   "a window on the picture fits, nothing moved");
	ck(ovl_place(g, (ovl_rect){ 35, 61, 958, 642 }, W, H, true, &dx, &dy) && !dx && !dy,
	   "within 4 px an edge is still centred, as before");
	ck(ovl_place(g, (ovl_rect){ 32, 44, 960, 640 }, W, H, true, &dx, &dy) && dx == 0 && dy == -20,
	   "the same size 20 px up: the picture moves up 20");
	ck(!ovl_place(g, (ovl_rect){ 32, 44, 960, 640 }, W, H, false, &dx, &dy),
	   "but not where it can't be moved (PICO-8)");
	ck(!ovl_place(g, (ovl_rect){ 0, 0, 1022, 683 }, W, H, true, &dx, &dy),
	   "another size anywhere doesn't fit");
	ck(ovl_game_rect("GBA", OVL_ASPECT, W, H, &g) &&
	   ovl_place(g, (ovl_rect){ 0, 0, 1024, 683 }, W, H, true, &dx, &dy) && dx == 0 && dy == -42,
	   "Aspect's picture at the top of the screen: up 42, not across (it fills the width)");
	ck(ovl_game_rect("GBA", OVL_STRETCH, W, H, &g) &&
	   ovl_place(g, (ovl_rect){ 0, 0, 1024, 768 }, W, H, true, &dx, &dy) && !dx && !dy,
	   "Stretch fills the screen: only a whole-screen window");

	{
		/* A frame with rounded corners, a grid, tints, and a fine grid */
		static uint32_t px[H][W];
		ovl_kind k;
		int x, y;

		for (y = 0; y < H; y++) for (x = 0; x < W; x++)
			px[y][x] = (x >= 32 && x < 992 && y >= 64 && y < 704) ? 0 : 0xff000000u;
		for (y = 0; y < 6; y++) for (x = 0; x < 6 - y; x++) px[64 + y][32 + x] = 0xff000000u;
		ck(ovl_measure(&px[0][0], W, H, W * 4, W, H, &w, &k) && k == OVL_FRAME &&
		   w.x == 32 && w.y == 64 && w.w == 960 && w.h == 640, "a frame, rounded corners and all");
		for (y = 64; y < 704; y++) for (x = 32; x < 992; x++)
			if (!(x % 4) || !(y % 4)) px[y][x] = 0x60000000u;
		ck(ovl_measure(&px[0][0], W, H, W * 4, W, H, &w, &k) && k == OVL_GRID &&
		   w.w == 960 && w.h == 640, "grid lines are a grid");
		for (y = 64; y < 704; y++) for (x = 32; x < 992; x++) px[y][x] = 0x40224411u;
		ck(ovl_measure(&px[0][0], W, H, W * 4, W, H, &w, &k) && k == OVL_TINT,
		   "an even colour over the game is a tint");
		for (y = 64; y < 704; y++) for (x = 32; x < 992; x++)
			px[y][x] = (uint32_t)(0x30 + (y - 64) * 0x50 / 640) << 24 | 0x00402010u;
		ck(ovl_measure(&px[0][0], W, H, W * 4, W, H, &w, &k) && k == OVL_TINT,
		   "and so is one that fades down the screen");
		for (y = 64; y < 704; y++) for (x = 32; x < 992; x++) px[y][x] = 0x80224411u;
		ck(ovl_measure(&px[0][0], W, H, W * 4, W, H, &w, &k) && k == OVL_TINT &&
		   w.x == 32 && w.y == 64 && w.w == 960 && w.h == 640,
		   "a tint at alpha 128 all over: its window found");
		for (y = 64; y < 704; y++) for (x = 32; x < 992; x++)
			px[y][x] = 0x33000000u | (x % 3 == 0 ? 0xbc0000u : x % 3 == 1 ? 0x00bc00u : 0x0000bcu);
		ck(ovl_measure(&px[0][0], W, H, W * 4, W, H, &w, &k) && k == OVL_GRID,
		   "faint red, green and blue stripes, as KrutzOtrem's Next Pixel, a grid");
		/* 2.8.9-test's review: sparse and faint grids read as frames when the
		 * pattern was only looked for in a window 10% drawn on */
		for (y = 64; y < 704; y++) for (x = 32; x < 992; x++)
			px[y][x] = !((x - 32) % 12) ? 0xa0000000u : 0;
		ck(ovl_measure(&px[0][0], W, H, W * 4, W, H, &w, &k) && k == OVL_GRID,
		   "a dark line every 12 px is a grid");
		for (y = 64; y < 704; y++) for (x = 32; x < 992; x++)
			px[y][x] = !((x - 32) % 5) && !((y - 64) % 5) ? 0xff000000u : 0;
		ck(ovl_measure(&px[0][0], W, H, W * 4, W, H, &w, &k) && k == OVL_GRID,
		   "an opaque dot every 5 px is a grid");
		for (y = 64; y < 704; y++) for (x = 32; x < 992; x++)
			px[y][x] = !((x - 32) % 4) || !((y - 64) % 4) ? 0x0e000000u : 0;
		ck(ovl_measure(&px[0][0], W, H, W * 4, W, H, &w, &k) && k == OVL_GRID,
		   "an LCD grid at alpha 14 is a grid");
		for (y = 0; y < H; y++) for (x = 0; x < W; x++) px[y][x] = 0xff000000u;
		ck(!ovl_measure(&px[0][0], W, H, W * 4, W, H, &w, &k), "no window, none");
	}
}

/* One shipped overlay: fits its console at the mode its name says, moved as
 * its design is, and is a grid or filter exactly when its name says so. */
static void shipped(const char *dir, const char *tag, const char *name)
{
	char path[1024], what[1200];
	SDL_Surface *raw, *img;
	ovl_rect win, g;
	ovl_kind kind = OVL_FRAME;
	bool fit_i, fit_a;
	int dxi = 0, dyi = 0, dxa = 0, dya = 0;
	bool movable = strcmp(tag, "PICO8") != 0;
	bool aspect = has(name, "(Aspect)"), y20 = has(name, "Special E.") && !strcmp(tag, "GBA") &&
	              (has(name, "Celebi") || has(name, "Latios") || has(name, "Mario & Luigi"));
	bool grid = has(name, "Grid") || has(name, "STN") || has(name, "PixelPop");

	snprintf(path, sizeof path, "%s/%s", dir, name);
	if (!(raw = IMG_Load(path)) || !(img = SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_ARGB8888, 0))) {
		snprintf(what, sizeof what, "%s/%s loads", tag, name);
		ck(0, what);
		if (raw) SDL_FreeSurface(raw);
		return;
	}
	SDL_FreeSurface(raw);
	SDL_LockSurface(img);
	ck(ovl_measure(img->pixels, img->w, img->h, (size_t)img->pitch, W, H, &win, &kind), path);
	SDL_UnlockSurface(img);
	SDL_FreeSurface(img);
	fit_i = ovl_game_rect(tag, OVL_INTEGER, W, H, &g) && ovl_place(g, win, W, H, movable, &dxi, &dyi);
	fit_a = ovl_game_rect(tag, OVL_ASPECT, W, H, &g) && ovl_place(g, win, W, H, movable, &dxa, &dya);
	snprintf(what, sizeof what, "%s/%s: window %dx%d+%d+%d, Integer %d (%d,%d), Aspect %d (%d,%d), kind %d",
	         tag, name, win.w, win.h, win.x, win.y, fit_i, dxi, dyi, fit_a, dxa, dya, (int)kind);
	if (!strcmp(tag, "PICO8")) ck(fit_i && !dxi && !dyi, what);
	else if (aspect) ck(fit_a && !dxa && !dya, what);
	else if (y20) ck(fit_i && dxi == 0 && dyi == -20, what);
	else ck(fit_i && !dxi && !dyi, what);
	ck(kind == (grid ? OVL_GRID : OVL_FRAME), what);
	if (getenv("OVLFIT_SAY")) printf("  %s\n", what);
}

int main(void)
{
	size_t i;
	int n = 0;

	rules();
	printf("the overlays ChaOS ships (res/overlays):\n");
	for (i = 0; i < sizeof CONSOLES / sizeof CONSOLES[0]; i++) {
		char dir[512];
		struct dirent *e;
		DIR *d;

		snprintf(dir, sizeof dir, "res/overlays/%s", CONSOLES[i].folder);
		if (!(d = opendir(dir))) continue;
		while ((e = readdir(d))) {
			const char *dot = strrchr(e->d_name, '.');

			if (e->d_name[0] == '.' || !dot || strcmp(dot, ".png")) continue;
			shipped(dir, CONSOLES[i].tag, e->d_name);
			n++;
		}
		closedir(d);
	}
	ck(n >= 100, "all of them were looked at");
	if (fails) { printf("%d FAILED\n", fails); return 1; }
	printf("ok: %d shipped overlays fit, where and how their names say\n", n);
	return 0;
}
