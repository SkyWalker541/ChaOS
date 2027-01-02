/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: wallpapers and Glow. See wallpaper.h. */
#include "wallpaper.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

const wall_own WALLS[WALLS_OURS] = {
	{ "Echo.jpg",        "classic" },
	{ "Fold.jpg",        "classic" },
	{ "Cut Paper.jpg",   "classic" },
	{ "Studio.jpg",      "fancy" },
	{ "Silk.jpg",        "fancy" },
	{ "Ridges.jpg",      "media" },
	{ "Grooves.jpg",     "media" },
	{ "Scatter.png",     "pixel" },
	{ "Grid.png",        "pixel" },
	{ "Bricks.png",      "pixel" },
	{ "Loot.png",        "pixel" },
	{ "Drift.png",       "pixelbig" },
	{ "Tube.jpg",        "pixelbig" },
	{ "Warp.png",        "pixelbig" },
	{ "Frames.png",      "pixelburst" },
	{ "Dither.png",      "pixelburst" },
	{ "Foothills.png",   "pixelburst" },
	{ "Skyline.png",     "pixelburst" },
};

const char *wall_theme(const char *name)
{
	int i;

	if (strncmp(name, WALL_OURS, sizeof WALL_OURS - 1)) return NULL;
	for (i = 0; i < WALLS_OURS; i++) if (!strcmp(name + sizeof WALL_OURS - 1, WALLS[i].file)) return WALLS[i].theme;
	return NULL;
}

static bool is_picture(const char *name)
{
	const char *dot = strrchr(name, '.');

	/* not a Mac's "._" twin of one, nor anything hidden */
	return name[0] != '.' && dot && strlen(name) < WALL_NAME &&
	       (!strcasecmp(dot, ".png") || !strcasecmp(dot, ".jpg") || !strcasecmp(dot, ".jpeg"));
}

static int by_name(const void *a, const void *b)
{
	const int c = strcasecmp(a, b);

	return c ? c : strcmp(a, b);
}

int wall_list(const char *dir, char (*names)[WALL_NAME], int max)
{
	DIR *d = opendir(dir);
	struct dirent *e;
	int n = 0;

	if (!d) return 0;
	while (n < max && (e = readdir(d)))
		if (is_picture(e->d_name)) memcpy(names[n++], e->d_name, strlen(e->d_name) + 1);      /* is_picture: it fits */
	closedir(d);
	qsort(names, (size_t)n, WALL_NAME, by_name);
	return n;
}

void wall_label(const char *name, char *out, size_t n)
{
	const char *dot;

	if (!strncmp(name, WALL_OURS, sizeof WALL_OURS - 1)) name += sizeof WALL_OURS - 1;
	dot = strrchr(name, '.');
	snprintf(out, n, "%.*s", dot && dot != name ? (int)(dot - name) : (int)strlen(name), name);
}

static unsigned be(const unsigned char *p, int n) { unsigned v = 0; while (n--) v = v << 8 | *p++; return v; }

/* The orientation in an EXIF block of n bytes, from its "II" or "MM"; 1 for none */
static int exif_turn(const unsigned char *t, size_t n)
{
	size_t at, i, count;
	bool le;
#define U16(p) (le ? (unsigned)((p)[0] | (p)[1] << 8) : be(p, 2))
#define U32(p) (le ? (unsigned)((p)[0] | (p)[1] << 8 | (p)[2] << 16) | (unsigned)(p)[3] << 24 : be(p, 4))
	if (n < 8 || (memcmp(t, "II", 2) && memcmp(t, "MM", 2))) return 1;
	le = t[0] == 'I';
	at = U32(t + 4);
	if (at > n - 2) return 1;
	count = U16(t + at);
	for (i = 0, at += 2; i < count && at + 12 <= n; i++, at += 12)
		if (U16(t + at) == 0x0112) {
			unsigned v = U16(t + at + 8);

			return v >= 1 && v <= 8 ? (int)v : 1;
		}
#undef U16
#undef U32
	return 1;
}

bool wall_peek(const unsigned char *b, size_t n, int *w, int *h, int *turn, bool *progressive)
{
	size_t i = 2;

	*turn = 1;
	*progressive = false;
	if (n >= 24 && !memcmp(b, "\x89PNG\r\n\x1a\n", 8)) {
		const unsigned pw = be(b + 16, 4), ph = be(b + 20, 4);

		if (!pw || !ph || pw > 0xFFFF || ph > 0xFFFF) return false;
		*w = (int)pw;
		*h = (int)ph;
		return true;
	}
	if (n < 4 || b[0] != 0xFF || b[1] != 0xD8) return false;
	while (i + 4 <= n) {
		unsigned m, len;

		if (b[i] != 0xFF) return false;
		m = b[i + 1];
		if (m == 0xFF) { i++; continue; }                                 /* padding */
		if (m == 0x01 || (m >= 0xD0 && m <= 0xD8)) { i += 2; continue; }   /* no length */
		len = be(b + i + 2, 2);
		if (len < 2) return false;
		if (m >= 0xC0 && m <= 0xCF && m != 0xC4 && m != 0xC8 && m != 0xCC) {
			if (i + 9 > n) return false;
			*progressive = (m & 3) == 2;
			*h = (int)be(b + i + 5, 2);
			*w = (int)be(b + i + 7, 2);
			return *w > 0 && *h > 0;
		}
		if (m == 0xE1 && len > 8 && i + 2 + len <= n && !memcmp(b + i + 4, "Exif\0\0", 6))
			*turn = exif_turn(b + i + 10, len - 8);
		i += 2 + len;
	}
	return false;
}

void wall_crop(int w, int h, int W, int H, int *x, int *y, int *cw, int *ch)
{
	if ((int64_t)w * H > (int64_t)h * W) {        /* wider than it: its sides go */
		*ch = h;
		*cw = (int)((int64_t)h * W / H);
	} else {
		*cw = w;
		*ch = (int)((int64_t)w * H / W);
	}
	if (*cw < 1) *cw = 1;
	if (*ch < 1) *ch = 1;
	*x = (w - *cw) / 2;
	*y = (h - *ch) / 2;
}

int wall_shade(int y, int H)
{
	/* the game's name is in the top fifth and the console's in the bottom
	 * quarter: eased, so that no edge shows */
	const int top = H / 5, low = H * 2 / 5;
	int64_t k = 0, most = 0;

	if (y < top) { k = (int64_t)(top - y) * 256 / top; most = 50; }
	else if (y >= H - low) { k = (int64_t)(y - (H - low) + 1) * 256 / low; most = 128; }
	k = k * k * (768 - 2 * k) / (256 * 256);      /* smoothstep, of 256 */
	return 256 - (int)(k * most / 256);
}

static void over(uint32_t p, uint32_t g, uint32_t c[3])
{
	const uint32_t a = p >> 24;
	int k;

	for (k = 0; k < 3; k++) {
		const int s = 16 - 8 * k;

		c[k] = a == 255 ? p >> s & 255 : ((p >> s & 255) * a + (g >> s & 255) * (255 - a) + 127) / 255;
	}
}

bool wall_make(wall_row row, void *ctx, int w, int h, int turn, uint32_t ground,
               uint32_t *out, int W, int H, bool shade)
{
	const bool side = turn >= 5;      /* on its side: made W by H turned, then put upright */
	const int tw = side ? H : W, th = side ? W : H;
	uint32_t *t = malloc((size_t)tw * th * sizeof *t);
	uint64_t *sum = calloc((size_t)tw * 3, sizeof *sum);
	uint32_t *near2 = malloc((size_t)tw * 6 * sizeof *near2);
	int cx, cy, cw, ch, x, y, k;

	if (!t || !sum || !near2) { free(t); free(sum); free(near2); return false; }
	wall_crop(w, h, tw, th, &cx, &cy, &cw, &ch);
	if (cw >= tw && ch >= th) {       /* down: each of its pixels counted once */
		for (y = 0; y < th; y++) {
			const int y0 = (int)((int64_t)ch * y / th), y1 = (int)((int64_t)ch * (y + 1) / th);
			int sy;

			memset(sum, 0, (size_t)tw * 3 * sizeof *sum);
			for (sy = y0; sy < y1; sy++) {
				const uint32_t *r = row(ctx, cy + sy) + cx;

				for (x = 0; x < tw; x++) {
					const int x0 = (int)((int64_t)cw * x / tw), x1 = (int)((int64_t)cw * (x + 1) / tw);
					int sx;

					for (sx = x0; sx < x1; sx++) {
						uint32_t c[3];

						over(r[sx], ground, c);
						for (k = 0; k < 3; k++) sum[x * 3 + k] += c[k];
					}
				}
			}
			for (x = 0; x < tw; x++) {
				const int x0 = (int)((int64_t)cw * x / tw), x1 = (int)((int64_t)cw * (x + 1) / tw);
				const uint64_t m = (uint64_t)(x1 - x0) * (uint64_t)(y1 - y0);
				uint32_t v = 0xFF;

				for (k = 0; k < 3; k++) v = v << 8 | (uint32_t)((sum[x * 3 + k] + m / 2) / m);
				t[(size_t)y * tw + x] = v;
			}
		}
	} else {                          /* up: between the four nearest */
		int have[2] = { -1, -1 };

		for (y = 0; y < th; y++) {
			int64_t fy = ((int64_t)(2 * y + 1) * ch * 128) / th - 128;
			int ya, yf, j;

			if (fy < 0) fy = 0;
			ya = (int)(fy >> 8);
			yf = (int)(fy & 255);
			if (ya >= ch - 1) { ya = ch - 1; yf = 0; }
			for (j = 0; j < 2; j++) {
				const int want = ya + j < ch ? ya + j : ch - 1;
				uint32_t *to = near2 + (size_t)(want & 1) * tw * 3;
				const uint32_t *r;

				if (have[want & 1] == want) continue;
				r = row(ctx, cy + want) + cx;
				for (x = 0; x < tw; x++) {
					int64_t fx = ((int64_t)(2 * x + 1) * cw * 128) / tw - 128;
					uint32_t a[3], b[3];
					int xa, xf;

					if (fx < 0) fx = 0;
					xa = (int)(fx >> 8);
					xf = (int)(fx & 255);
					if (xa >= cw - 1) { xa = cw - 1; xf = 0; }
					over(r[xa], ground, a);
					over(r[xf ? xa + 1 : xa], ground, b);
					for (k = 0; k < 3; k++) to[x * 3 + k] = a[k] * (256 - xf) + b[k] * xf;
				}
				have[want & 1] = want;
			}
			for (x = 0; x < tw; x++) {
				const uint32_t *a = near2 + (size_t)(ya & 1) * tw * 3 + x * 3;
				const uint32_t *b = yf ? near2 + (size_t)((ya + 1) & 1) * tw * 3 + x * 3 : a;
				uint32_t v = 0xFF;

				for (k = 0; k < 3; k++) v = v << 8 | (a[k] * (256 - yf) + b[k] * yf + 32768) >> 16;
				t[(size_t)y * tw + x] = v;
			}
		}
	}
	for (y = 0; y < H; y++) {
		const uint32_t s = shade ? (uint32_t)wall_shade(y, H) : 256;

		for (x = 0; x < W; x++) {
			int sx = x, sy = y;
			uint32_t p;

			switch (turn) {
			case 2: sx = W - 1 - x; break;
			case 3: sx = W - 1 - x; sy = H - 1 - y; break;
			case 4: sy = H - 1 - y; break;
			case 5: sx = y; sy = x; break;
			case 6: sx = y; sy = W - 1 - x; break;
			case 7: sx = H - 1 - y; sy = W - 1 - x; break;
			case 8: sx = H - 1 - y; sy = x; break;
			default: break;
			}
			p = t[(size_t)sy * tw + sx];
			out[(size_t)y * W + x] = 0xFF000000u | ((p >> 16 & 255) * s >> 8) << 16 | ((p >> 8 & 255) * s >> 8) << 8 | ((p & 255) * s >> 8);
		}
	}
	free(t); free(sum); free(near2);
	return true;
}

static int ten_step(int v, int d, int most)
{
	v = v < 0 ? 0 : v > most ? most : (v + 5) / 10 * 10;
	return (v + d * 10 + most + 10) % (most + 10);
}

int glow_step(int v, int d) { return ten_step(v, d, 100); }
int wall_bright_step(int v, int d) { return ten_step(v - 10, d, 90) + 10; }
