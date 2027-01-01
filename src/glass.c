/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "glass.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

const glass_mat GLASS[GLASS_COUNT] = {
	{ "off",    "Off",           0, 0, 0, 0 },
	{ "purple", "Atomic Purple", 0x48288C, 169, 77, 0xC9B2FF },
	{ "smoke",  "Smoked Black",  0x111018, 179, 77, 0xC8C6D4 },
	{ "ice",    "Ice Blue",      0x124268, 169, 77, 0xAEE2FF },
	{ "crt",    "CRT Green",     0x0A3022, 184, 77, 0xA5F2C4 },
	{ "clear",  "Clear",         0x6E7288, 90, 138, 0xFFFFFF },
};

int glass_index(const char *id)
{
	int i;

	for (i = 0; id && i < GLASS_COUNT; i++) if (!strcmp(GLASS[i].id, id)) return i;
	return GLASS_OFF;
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

/* The circuit board: runs of two pixels, some straight, some with a bend, each
 * from a round pad. The same every time. */
static void traces(uint8_t *m, int w, int h)
{
	unsigned s = (unsigned)(w * 7 + h) | 1;
	int i, j, k, n = w < 16 || h < 16 ? 0 : (int)((long)w * h / 11000);

#define NEXT() (s = s * 1103515245u + 12345u, (int)(s >> 16 & 0x7fff))
#define DOT(X, Y) do { int qx = (X), qy = (Y); if (qx >= 0 && qy >= 0 && qx < w && qy < h) m[(long)qy * w + qx] = 1; } while (0)
	for (i = 0; i < n; i++) {
		int x = NEXT() % (w / 16) * 16, y = NEXT() % (h / 16) * 16, d = NEXT() & 1 ? 1 : -1;
		int run = (2 + NEXT() % 7) * 16, drop = NEXT() % 6 * 16;

		for (j = -4; j <= 4; j++) for (k = -4; k <= 4; k++) if (j * j + k * k <= 18) DOT(x + j, y + k);
		for (j = 0; j < run; j++, x += d) { DOT(x, y); DOT(x, y + 1); }
		for (j = 0; j < 24; j++, x += d, y++) { DOT(x, y); DOT(x + 1, y); DOT(x, y + 1); }
		for (j = 0; j < drop; j++, y++) { DOT(x, y); DOT(x + 1, y); }
	}
#undef DOT
#undef NEXT
}

static void piece(uint32_t *out, int w, int h, int r, int mat, bool pill, bool lit)
{
	const glass_mat *g = &GLASS[mat > 0 && mat < GLASS_COUNT ? mat : 1];
	const int P = GLASS_PAD, W = w + P * 2, H = h + P * 2, edge = r + 3;
	uint8_t *m = NULL;
	int x, y;

	if (r > h / 2) r = h / 2;
	if (r > w / 2) r = w / 2;
	if (!pill && (m = calloc((size_t)w, (size_t)h))) traces(m, w, h);
	for (y = 0; y < H; y++) {
		const int iy = y - P;
		const float shine = iy < 0 || iy >= h ? 0 : (float)(lit ? .17 : .15) * fmaxf(0, 1 - (float)iy / (h < 120 ? h : 120));
		col c = { 0, 0, 0, 0 };
		uint32_t *row = out + (long)y * W, plain, trace;

		if (lit) c = over(c, 0xFFFFFF, .13f);
		else {
			c = over(c, g->rgb, g->tint / 256.0f);
			c = over(c, 0x0A0814, g->shade / 256.0f);
		}
		if (!lit && !(iy & 3)) c = over(c, 0xFFFFFF, .022f);      /* a tube's lines, hardly there */
		plain = pack(over(c, 0xFFFFFF, shine));
		trace = pack(over(over(c, g->trace, .085f), 0xFFFFFF, shine));
		for (x = 0; x < W; x++) {
			const int ix = x - P;
			float o, in, rim, light, sh;
			col q;

			/* most of it: no edge near */
			if (ix >= edge && ix < w - edge && iy >= 3 && iy < h - 3) {
				row[x] = m && m[(long)iy * w + ix] ? trace : plain;
				continue;
			}
			o = outside(ix + .5f, iy + .5f, (float)w, (float)h, (float)r);
			in = o <= -.5f ? 1 : o >= .5f ? 0 : .5f - o;
			/* the shadow, under none of it */
			sh = outside(ix + .5f, iy + .5f - 5, (float)w, (float)h, (float)r);
			sh = sh >= 15 ? 0 : sh <= 0 ? 1 : 1 - sh / 15;
			q = (col){ 0, 0, 0, (1 - in) * sh * sh * (pill ? .34f : .5f) };
			if (in > 0) {
				col b = m && ix >= 0 && iy >= 0 && ix < w && iy < h && m[(long)iy * w + ix] ? over(c, g->trace, .085f) : c;

				b = over(b, 0xFFFFFF, shine);
				/* the rim, two pixels: the light is above, to the left */
				rim = o < -2.5f ? 0 : o > -1.5f ? 1 : o + 2.5f;
				light = (float)iy / h;
				if (!pill) light = light * .6f + (float)ix / w * .4f;
				light = light < .5f ? .62f - light * .92f : .16f + (light - .5f) * .36f;
				b = over(b, 0xFFFFFF, rim * light);
				/* the two side by side in this pixel */
				{
					float a = b.a * in + q.a;

					q = a > 0 ? (col){ b.r * b.a * in / a, b.g * b.a * in / a, b.b * b.a * in / a, a } : q;
				}
			}
			row[x] = pack(q);
		}
	}
	free(m);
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
