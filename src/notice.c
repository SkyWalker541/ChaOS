/* SPDX-License-Identifier: GPL-3.0-or-later */
/* See notice.h for why the launcher draws this and Diatom shows it. */
#include <SDL.h>
#include <SDL_ttf.h>
#include <SDL_image.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "notice.h"
#include "platform.h"
#include "ui.h"

#define NOTICE_MAX_W 1024        /* Diatom refuses anything wider */
#define NOTICE_MAX_H 256

/* One pixel of the destination, straight alpha, BGRA byte order - which is
 * what SDL_PIXELFORMAT_ARGB8888 already is in memory on a little-endian host,
 * and both ends of this are little-endian. */
static void blend(uint8_t *dst, unsigned b, unsigned g, unsigned r, unsigned a)
{
	if (a == 0) return;
	if (a == 255) {
		dst[0] = (uint8_t)b; dst[1] = (uint8_t)g;
		dst[2] = (uint8_t)r; dst[3] = 255;
		return;
	}
	dst[0] = (uint8_t)((b * a + dst[0] * (255 - a) + 127) / 255);
	dst[1] = (uint8_t)((g * a + dst[1] * (255 - a) + 127) / 255);
	dst[2] = (uint8_t)((r * a + dst[2] * (255 - a) + 127) / 255);
	dst[3] = (uint8_t)(a + dst[3] * (255 - a) / 255);
}

static void draw_text(uint8_t *out, int ow, int oh, TTF_Font *f,
                      const char *s, int x, int y, SDL_Color col)
{
	SDL_Surface *t;
	int sx, sy, up;

	if (!f || !s || !*s) return;
	t = ui_line(f, s, col, false, &up);
	if (!t) return;
	y += up;

	/* Blended gives ARGB8888 with per-pixel alpha - the antialiasing is IN
	 * the alpha, so ignoring it would give the text hard jagged edges over
	 * the game. */
	for (sy = 0; sy < t->h; sy++) {
		const uint8_t *row = (const uint8_t *)t->pixels + (size_t)sy * t->pitch;
		int dy = y + sy;

		if (dy < 0 || dy >= oh) continue;
		for (sx = 0; sx < t->w; sx++) {
			int dx = x + sx;

			if (dx < 0 || dx >= ow) continue;
			blend(out + ((size_t)dy * ow + dx) * 4,
			      row[sx * 4 + 0], row[sx * 4 + 1],
			      row[sx * 4 + 2], row[sx * 4 + 3]);
		}
	}
	SDL_FreeSurface(t);
}

/* ChaOS: the menus' accent, for the border; MENU > Menu Color */
static unsigned g_accent = 0xFF7A2F;
static double g_accent_k = 1.0;
void notice_set_accent(unsigned rgb, int a) { g_accent = rgb; g_accent_k = a / 255.0; }

/* How much of pixel x,y is inside a rounded rectangle x0,y0 w x h, radius rad:
 * 0..1, antialiased along the arc */
static double round_cover(int x, int y, int x0, int y0, int w, int h, int rad)
{
	int lx = x - x0, ly = y - y0;
	int dx = lx < rad ? rad - lx : (lx >= w - rad ? lx - (w - rad - 1) : 0);
	int dy = ly < rad ? rad - ly : (ly >= h - rad ? ly - (h - rad - 1) : 0);
	double d;

	if (lx < 0 || ly < 0 || lx >= w || ly >= h) return 0.0;
	if (!dx || !dy) return 1.0;
	d = sqrt((double)dx * dx + (double)dy * dy) - rad;
	return d > 0.5 ? 0.0 : d > -0.5 ? 0.5 - d : 1.0;
}

/* Pixel Burst: the same test with the corners cut in two 4px steps, the
 * way ui_round_rect cuts them, and no antialiasing anywhere. */
static double step_cover(int x, int y, int x0, int y0, int w, int h, int c)
{
	int lx = x - x0, ly = y - y0, ex, ey;

	if (lx < 0 || ly < 0 || lx >= w || ly >= h) return 0.0;
	ex = lx < w - 1 - lx ? lx : w - 1 - lx;
	ey = ly < h - 1 - ly ? ly : h - 1 - ly;
	if ((ex < c * 2 && ey < c) || (ex < c && ey < c * 2)) return 0.0;
	return 1.0;
}

/* ChaOS: `pic`, when there is one, drawn at the panel's left, as tall as the
 * two lines, its own shape kept - a save slot's frame beside what the note
 * says about it */
static uint8_t *render(const char *heading, const char *body, SDL_Surface *pic, int *wide, int *tall)
{
	/* The NAME is the line worth reading, so it gets the larger face and the
	 * brighter ink; "Achievement unlocked" is context and sits above it,
	 * smaller and dimmer. These were the other way round in the first
	 * version, which put the least interesting words in the biggest type -
	 * obvious the moment it was rendered and looked at, and invisible while
	 * it was only being reasoned about. UI_F_LABEL is 48 and UI_F_MENU 43. */
	TTF_Font *fh = ui_font(UI_F_MENU), *fb = ui_font(UI_F_LABEL);
	int padx, pady, gap, w, h, x, y, corner, maxw, picw = 0, pich = 0, tx = 0;
	char headfit[192], bodyfit[192];
	uint8_t *px;
	/* ChaOS: the menus' look - their panel, its border in the menus' accent,
	 * and their inks: the heading as a menu's notes, the body as its rows */
	const SDL_Color WHITE = UI_TEXT;
	const SDL_Color DIM   = UI_TEXT_DIM;
	/* half the menus' border, as it always was; Pixel Burst's solid one is six */
	const int bw = ui_pixel() ? 6 : UI_PANEL_BORDER / 2;

	if (!fb) return NULL;
	if (!fh) fh = fb;

	/* Tighter than square. A notice sits over someone's game for four
	 * seconds, so it should be the words and little else - the first version
	 * used one padding value everywhere and read as a slab with text in the
	 * middle of it.
	 *
	 * The vertical is smaller than the horizontal because the two lines carry
	 * their own leading already, and the body's descender space is subtracted
	 * outright: TTF_FontDescent is negative, and without this the gap under
	 * the last line is a descender deep even when nothing descends. The same
	 * trick menu_draw uses to stop its rows riding high. */
	padx = ui_font_line(UI_F_MENU) / 3 + bw;
	pady = ui_font_line(UI_F_MENU) / 6 + bw;
	/* Between the two lines, as much again as above and below them (TortOS
	 * 2.2.0): the heading's line height alone left a descender all but
	 * touching a capital under it. */
	gap = pady - bw;

	/* A margin off the panel edge as well as off Diatom's hard limit: a
	 * notice that runs the full width of the screen stops reading as a thing
	 * laid over the game and starts reading as part of it. */
	maxw = TORTOS_SCREEN_W * 5 / 6;
	if (maxw > NOTICE_MAX_W) maxw = NOTICE_MAX_W;
	maxw -= padx * 2;
	/* Not optional. Diatom REFUSES an overlay wider than the panel rather than
	 * clipping it, which is the right call there and means a long name would
	 * silently show nothing at all. 144 of the achievement titles in the
	 * 180-ROM test library are over 40 characters and the longest is 64 -
	 * "From Johnny, Harris, Brooklyn Bob, and Reggie! Yeah Even Reggie!" - so
	 * this is the common case, not the edge. */
	ui_fit_text(fb, body, bodyfit, sizeof bodyfit, maxw);
	ui_fit_text(fh, heading, headfit, sizeof headfit, maxw);
	body = bodyfit;
	heading = headfit;

	w = ui_text_width(fb, body);
	x = ui_text_width(fh, heading);
	if (x > w) w = x;
	w += padx * 2;
	h = ui_font_line(UI_F_MENU) + gap + ui_font_line(UI_F_LABEL) + pady * 2
	    + TTF_FontDescent(fb) / 3;
	/* the picture: as tall as the panel's inside less a margin, as wide as
	 * its shape makes it, and a gap as wide as the text's own padding */
	pich = pic && pic->h > 0 ? h - bw * 2 - pady : 0;
	picw = pich ? (int)((double)pich * pic->w / pic->h + 0.5) : 0;
	if (picw > pich * 2) picw = pich * 2;
	if (picw > 0) w += picw + padx - bw;
	if (w > NOTICE_MAX_W) w = NOTICE_MAX_W;
	if (h > NOTICE_MAX_H) h = NOTICE_MAX_H;
	if (w <= 0 || h <= 0) return NULL;

	px = calloc((size_t)w * (size_t)h, 4);
	if (!px) return NULL;

	/* The menu's panel, as ui_panel draws it: a rounded border in the accent,
	 * solid at the face and clear at its outer edge, round a near-opaque face. (TortOS's notice was a dark slab with a blue
	 * heading, the one thing in a game that did not look like the rest.) */
	corner = 20;
	for (y = 0; y < h; y++) {
		for (x = 0; x < w; x++) {
			bool px8 = ui_pixel();
			double out = px8 ? step_cover(x, y, 0, 0, w, h, 4)
			                 : round_cover(x, y, 0, 0, w, h, corner);
			double in = px8 ? step_cover(x, y, bw, bw, w - bw * 2, h - bw * 2, 4)
			                : round_cover(x, y, bw, bw, w - bw * 2, h - bw * 2, corner - bw);
			uint8_t *d = px + ((size_t)y * w + x) * 4;

			if (out <= 0.0) continue;
			if (!px8) {
				/* how far past the face this pixel is, round its corners too */
				int r = corner - bw, x2 = w - bw - r, y2 = h - bw - r;
				double cx = x + 0.5 < bw + r ? bw + r - x - 0.5 : x + 0.5 > x2 ? x + 0.5 - x2 : 0.0;
				double cy = y + 0.5 < bw + r ? bw + r - y - 0.5 : y + 0.5 > y2 ? y + 0.5 - y2 : 0.0;

				out = ui_border_at(sqrt(cx * cx + cy * cy) - r, bw) * g_accent_k;
				/* both at once, and straight alpha, as Diatom reads it: blend
				 * onto nothing would leave the see-through part dark */
				{
					double fa = in * 250.0 / 255.0, al = fa + (1.0 - in) * out;
					double k = al > 0.0 ? fa / al : 0.0;
					double ab = g_accent & 255, ag = (g_accent >> 8) & 255, ar = (g_accent >> 16) & 255;

					d[0] = (uint8_t)(ab + (32 - ab) * k + 0.5);
					d[1] = (uint8_t)(ag + (24 - ag) * k + 0.5);
					d[2] = (uint8_t)(ar + (22 - ar) * k + 0.5);
					d[3] = (uint8_t)(al * 255.0 + 0.5);
				}
				continue;
			}
			blend(d, g_accent & 255, (g_accent >> 8) & 255, (g_accent >> 16) & 255,
			      (unsigned)(255 * out));
			if (in > 0.0) blend(d, 0x1C, 0x15, 0x17, 252);   /* ground #17151C */
		}
	}

	/* Both lines centered, not left-aligned. The slab is as wide as its wider
	 * line, so the shorter one sat against the left edge with a gap after it -
	 * which reads as text that failed to fill rather than as a caption. It is
	 * also what menu_draw does with a heading, so the two agree. */
	if (picw > 0) {
		/* nearest, as the game's own pixels are; opaque, inside the border */
		SDL_Surface *sc = SDL_CreateRGBSurfaceWithFormat(0, picw, pich, 32,
		                                                 SDL_PIXELFORMAT_ARGB8888);
		int py0 = (h - pich) / 2, px0 = padx - padx / 3;

		if (sc && SDL_BlitScaled(pic, NULL, sc, NULL) == 0) {
			for (y = 0; y < pich && py0 + y < h; y++) {
				const uint8_t *row = (const uint8_t *)sc->pixels + (size_t)y * sc->pitch;

				for (x = 0; x < picw && px0 + x < w; x++)
					blend(px + ((size_t)(py0 + y) * w + px0 + x) * 4,
					      row[x * 4 + 0], row[x * 4 + 1], row[x * 4 + 2], 255);
			}
		}
		if (sc) SDL_FreeSurface(sc);
		tx = px0 + picw + padx / 3;
	}
	/* both lines centered in what the picture leaves */
	draw_text(px, w, h, fh, heading,
	          tx + (w - tx - ui_text_width(fh, heading)) / 2, pady, DIM);
	draw_text(px, w, h, fb, body,
	          tx + (w - tx - ui_text_width(fb, body)) / 2,
	          pady + ui_font_line(UI_F_MENU) + gap, WHITE);

	*wide = w;
	*tall = h;
	return px;
}

void (*notice_over)(unsigned char *px, int w, int h);

/* To the file Diatom shows */
static bool put(uint8_t *px, int w, int h, const char *path)
{
	FILE *f = px ? fopen(path, "wb") : NULL;
	unsigned char hdr[8];

	if (!f) { free(px); return false; }
	if (notice_over) notice_over(px, w, h);
	memcpy(hdr, "DTOV", 4);
	hdr[4] = (unsigned char)w;  hdr[5] = (unsigned char)(w >> 8);
	hdr[6] = (unsigned char)h;  hdr[7] = (unsigned char)(h >> 8);
	if (fwrite(hdr, 1, sizeof hdr, f) != sizeof hdr ||
	    fwrite(px, 4, (size_t)w * (size_t)h, f) != (size_t)w * (size_t)h) {
		fclose(f);
		free(px);
		return false;
	}
	fclose(f);
	free(px);
	return true;
}

bool notice_render(const char *heading, const char *body, const char *path)
{
	int w = 0, h = 0;
	uint8_t *px = render(heading, body, NULL, &w, &h);

	return put(px, w, h, path);
}

bool notice_render_pic(const char *heading, const char *body, const char *bmp,
                       const char *path)
{
	SDL_Surface *pic = bmp && *bmp ? IMG_Load(bmp) : NULL;
	int w = 0, h = 0;
	uint8_t *px = render(heading, body, pic, &w, &h);
	bool ok = put(px, w, h, path);

	if (pic) SDL_FreeSurface(pic);
	return ok;
}

unsigned char *notice_pixels(const char *heading, const char *body, int *w, int *h)
{
	uint8_t *px = render(heading, body, NULL, w, h);

	if (px && notice_over) notice_over(px, *w, *h);
	return px;
}

SDL_Texture *notice_texture(SDL_Renderer *r, const char *heading, const char *body)
{
	int w = 0, h = 0;
	uint8_t *px = render(heading, body, NULL, &w, &h);
	SDL_Texture *t = px ? SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, w, h) : NULL;

	if (t && SDL_UpdateTexture(t, NULL, px, w * 4) != 0) { SDL_DestroyTexture(t); t = NULL; }
	if (t) SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
	free(px);
	return t;
}
