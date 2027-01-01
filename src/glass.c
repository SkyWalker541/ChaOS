/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "glass.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

const glass_mat GLASS[GLASS_COUNT] = {
	{ "off",    "Off",           0, 0, 0, 0, 0, 0, 0 },
	{ "purple", "Atomic Purple", 0x48288C, 169, 77, 0xC9B2FF, 0xFFFFFF, 0xFFFFFF, 33 },
	{ "smoke",  "Smoked Black",  0x111018, 179, 77, 0xC8C6D4, 0xFFFFFF, 0xFFFFFF, 33 },
	{ "ice",    "Ice Blue",      0x124268, 169, 77, 0xAEE2FF, 0xFFFFFF, 0xFFFFFF, 33 },
	{ "crt",    "CRT Green",     0x0A3022, 184, 77, 0xA5F2C4, 0xFFFFFF, 0xFFFFFF, 33 },
	{ "clear",  "Clear",         0x6E7288, 90, 138, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 33 },
};

int glass_index(const char *id)
{
	int i;

	for (i = 0; id && i < GLASS_COUNT; i++) if (!strcmp(GLASS[i].id, id)) return i;
	return GLASS_OFF;
}

static unsigned mix(unsigned a, unsigned b, int of256)
{
	unsigned o = 0;
	int k;

	for (k = 0; k < 24; k += 8) o |= (unsigned)((int)(a >> k & 255) + ((int)(b >> k & 255) - (int)(a >> k & 255)) * of256 / 256) << k;
	return o;
}

glass_mat glass_of(int mat)
{
	if (mat >= GLASS_PAGE && mat < GLASS_ALL) {
		const cl_look *l = &CL_LOOK_LIST[mat - GLASS_PAGE];

		/* nearly all paper: the words under it are not to be read through it.
		 * A light page's chosen row is darker than its highlight, for white
		 * words on it under the light */
		return (glass_mat){ l->key, l->label, l->bar, 250, 0, l->rule, l->dark ? 0xFFFFFF : l->rule,
		                    l->dark ? l->hi : mix(l->hi, l->ink, 145), l->dark ? 226 : 250 };
	}
	return GLASS[mat > 0 && mat < GLASS_COUNT ? mat : 1];
}

typedef struct { float r, g, b, a; } col;     /* 0 to 1, not premultiplied */

static col over(col u, unsigned rgb, float a)
{
	col o;

	o.a = a + u.a * (1 - a);
	if (o.a <= 0) return (col){ 0, 0, 0, 0 };
	o.r = ((rgb >> 16 & 255) / 255.0f * a + u.r * u.a * (1 - a)) / o.a;
	o.g = ((rgb >> 8 & 255) / 255.0f * a + u.g * u.a * (1 - a)) / o.a;
	o.b = ((rgb & 255) / 255.0f * a + u.b * u.a * (1 - a)) / o.a;
	return o;
}

static uint32_t pack(col c)
{
	return (uint32_t)(c.a * 255 + .5f) << 24 | (uint32_t)(c.r * 255 + .5f) << 16 |
	       (uint32_t)(c.g * 255 + .5f) << 8 | (uint32_t)(c.b * 255 + .5f);
}

/* how far outside a rounded box a point is; less than nothing inside */
static float outside(float x, float y, float w, float h, float r)
{
	float dx = fabsf(x - w / 2) - (w / 2 - r), dy = fabsf(y - h / 2) - (h / 2 - r);
	float ax = dx > 0 ? dx : 0, ay = dy > 0 ? dy : 0;

	return sqrtf(ax * ax + ay * ay) + (dx > dy ? (dx < 0 ? dx : 0) : (dy < 0 ? dy : 0)) - r;
}

static void piece(uint32_t *out, int w, int h, int r, int mat, bool pill, bool lit)
{
	const glass_mat m = glass_of(mat), *g = &m;
	const int P = GLASS_PAD, W = w + P * 2, H = h + P * 2, edge = r + 3;
	int x, y;

	if (r > h / 2) r = h / 2;
	if (r > w / 2) r = w / 2;
	for (y = 0; y < H; y++) {
		const int iy = y - P;
		const float shine = iy < 0 || iy >= h ? 0 : (float)(lit ? .17 : .15) * fmaxf(0, 1 - (float)iy / (h < 120 ? h : 120));
		col c = { 0, 0, 0, 0 };
		uint32_t *row = out + (long)y * W, plain;

		if (lit) c = over(c, g->lit, g->lit_a / 256.0f);
		else {
			c = over(c, g->rgb, g->tint / 256.0f);
			c = over(c, 0x0A0814, g->shade / 256.0f);
		}
		if (!lit && !(iy & 3)) c = over(c, 0xFFFFFF, .022f);      /* a tube's lines, hardly there */
		plain = pack(over(c, 0xFFFFFF, shine));
		for (x = 0; x < W; x++) {
			const int ix = x - P;
			float o, in, rim, light, sh;
			col q;

			/* most of it: no edge near */
			if (ix >= edge && ix < w - edge && iy >= 3 && iy < h - 3) {
				row[x] = plain;
				continue;
			}
			o = outside(ix + .5f, iy + .5f, (float)w, (float)h, (float)r);
			in = o <= -.5f ? 1 : o >= .5f ? 0 : .5f - o;
			/* the shadow, under none of it */
			sh = outside(ix + .5f, iy + .5f - 5, (float)w, (float)h, (float)r);
			sh = sh >= 15 ? 0 : sh <= 0 ? 1 : 1 - sh / 15;
			q = (col){ 0, 0, 0, (1 - in) * sh * sh * (pill ? .34f : .5f) };
			if (in > 0) {
				col b = over(c, 0xFFFFFF, shine);

				/* the rim, two pixels: the light is above, to the left */
				rim = o < -2.5f ? 0 : o > -1.5f ? 1 : o + 2.5f;
				light = (float)iy / h;
				if (!pill) light = light * .6f + (float)ix / w * .4f;
				light = light < .5f ? .62f - light * .92f : .16f + (light - .5f) * .36f;
				b = over(b, g->rim, rim * light);
				/* the two side by side in this pixel */
				{
					float a = b.a * in + q.a;

					q = a > 0 ? (col){ b.r * b.a * in / a, b.g * b.a * in / a, b.b * b.a * in / a, a } : q;
				}
			}
			row[x] = pack(q);
		}
	}
}

/* ---- Pixel Burst's: the same plastic in squares of GLASS_CELL. Steps for
 * corners, a dither for the light, a hard shadow, and the theme's own cream
 * rim and dark line. */
#define CELL GLASS_CELL

/* whether a cell, so far from each end, is in the shape; its corners are cut */
static bool in_px(int cx, int cy, int rcx, int rcy, bool pill)
{
	static const unsigned char CUT[2][4] = { { 4, 2, 1, 1 }, { 2, 1, 0, 0 } };
	int x = cx < rcx ? cx : rcx, y = cy < rcy ? cy : rcy;

	return x >= 0 && y >= 0 && (y > 3 || x >= CUT[pill][y]);
}

static void piece_px(uint32_t *out, int w, int h, int mat, bool pill, bool lit)
{
	static const unsigned char BAYER[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
	const glass_mat m = glass_of(mat), *g = &m;
	const int P = GLASS_PAD, W = w + P * 2, H = h + P * 2;
	const int off = pill ? CELL : CELL * 2;
	int x, y;

	for (y = 0; y < H; y++) {
		const int iy = y - P;
		uint32_t *row = out + (long)y * W;

		/* each cell has one color: worked out at its first pixel, and the
		 * line copied for the rest of it */
		for (x = 0; x < W; x++) {
			const int ix = x - P;
/* cells from the start and from the end, so both edges are whole ones */
#define FROM(v) ((v) < 0 ? -1 : (v) / CELL)
			const int cx = FROM(ix), cy = FROM(iy), rx = FROM(w - 1 - ix), ry = FROM(h - 1 - iy);
			col c = { 0, 0, 0, 0 };

			if (!in_px(cx, cy, rx, ry, pill)) {
				if (in_px(FROM(ix - off), FROM(iy - off), FROM(w - 1 - ix + off), FROM(h - 1 - iy + off), pill))
					c = (col){ 0, 0, 0, pill ? .30f : .42f };
				row[x] = pack(c);
				continue;
			}
			if (!in_px(cx - 1, cy, rx - 1, ry, pill) || !in_px(cx, cy - 1, rx, ry - 1, pill)) {
				row[x] = pack(over(c, lit ? 0xFFFFFF : 0xF4EAD5, lit ? .62f : pill ? .55f : .88f));
				continue;
			}
			if (lit) c = over(c, g->lit, g->lit_a < 64 ? .20f : g->lit_a / 256.0f);
			else {
				c = over(c, g->rgb, g->tint / 256.0f);
				c = over(c, 0x0A0814, g->shade / 256.0f);
			}
			if (!pill && (!in_px(cx - 2, cy, rx - 2, ry, pill) || !in_px(cx, cy - 2, rx, ry - 2, pill))) {
				row[x] = pack(over(c, 0x17151C, .7f));
				continue;
			}
			if (!pill) {
				/* the light from above, thinning out in dots */
				if (BAYER[cy & 3][cx & 3] < 13 - cy / 2) c = over(c, 0xFFFFFF, .055f);
			} else if (cy < 2) c = over(c, 0xFFFFFF, .07f);
			row[x] = pack(c);
#undef FROM
		}
	}
}

void glass_panel_px(uint32_t *out, int w, int h, int mat) { piece_px(out, w, h, mat, false, false); }
void glass_pill_px(uint32_t *out, int w, int h, int mat, bool lit) { piece_px(out, w, h, mat, true, lit); }

void glass_chunky(uint32_t *px, int w, int h)
{
	static const signed char BAYER[4][4] = { { -8, 0, -6, 2 }, { 4, -4, 6, -2 }, { -5, 3, -7, 1 }, { 7, -1, 5, -3 } };
	int x, y, k;

	for (y = 0; y + 1 < h; y += 2) for (x = 0; x + 1 < w; x += 2) {
		uint32_t p = px[(long)y * w + x], o = 0xFF000000u;
		const int d = BAYER[y / 2 & 3][x / 2 & 3];

		for (k = 0; k < 24; k += 8) {
			int v = ((int)(p >> k & 255) + d + 8) / 16 * 16;

			o |= (uint32_t)(v < 0 ? 0 : v > 255 ? 255 : v) << k;
		}
		px[(long)y * w + x] = px[(long)y * w + x + 1] = px[(long)(y + 1) * w + x] = px[(long)(y + 1) * w + x + 1] = o;
	}
}

void glass_look(int mat, cl_look *l)
{
	const glass_mat m = glass_of(mat), *g = &m;
	const unsigned bg = mix(g->rgb, 0x0A0814, mat == GLASS_PAGE - 1 ? 160 : 116);

	*l = (cl_look){ g->id, g->name, true, bg, mix(bg, 0xFFFFFF, 16), mix(bg, g->line, 76), 0xEDEDF2, 0xBFBFCF,
	                mix(bg, 0xFFFFFF, 46), 0xFFFFFF, mix(bg, 0xFFFFFF, 130), mix(bg, 0x000000, 120), mix(bg, 0xFFFFFF, 46), 0xE8C890 };
}

void glass_panel(uint32_t *out, int w, int h, int r, int mat) { piece(out, w, h, r, mat, false, false); }
void glass_pill(uint32_t *out, int w, int h, int r, int mat, bool lit) { piece(out, w, h, r, mat, true, lit); }

unsigned glass_ink(unsigned rgb)
{
	int r = rgb >> 16 & 255, g = rgb >> 8 & 255, b = rgb & 255;

	while (r * 299 + g * 587 + b * 114 < 150000) {
		r += (255 - r) / 12 + 1;
		g += (255 - g) / 12 + 1;
		b += (255 - b) / 12 + 1;
		r = r > 255 ? 255 : r;
		g = g > 255 ? 255 : g;
		b = b > 255 ? 255 : b;
	}
	return (unsigned)r << 16 | (unsigned)g << 8 | (unsigned)b;
}

float glass_fade(bool now, bool none, bool was_none, float f)
{
	if (now) return none ? 1 - f : f;
	return none || was_none ? 0 : 1 - f;
}
