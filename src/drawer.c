/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdlib.h>
#include <string.h>

#include "drawer.h"

/* One pass of a box blur along `n` pixels `step` apart, the ends held */
static void box(const uint32_t *in, uint32_t *out, int n, int step, int radius)
{
	int c, i, size = 2 * radius + 1;

	for (i = 0; i < n; i++) out[i * step] = 0xFF000000u;
	for (c = 0; c < 24; c += 8) {
		unsigned sum = 0;

		for (i = -radius; i <= radius; i++)
			sum += in[(i < 0 ? 0 : i >= n ? n - 1 : i) * step] >> c & 255;
		for (i = 0; i < n; i++) {
			int gone = i - radius, next = i + radius + 1;

			out[i * step] |= (sum + (unsigned)size / 2) / (unsigned)size << c;
			sum += in[(next >= n ? n - 1 : next) * step] >> c & 255;
			sum -= in[(gone < 0 ? 0 : gone) * step] >> c & 255;
		}
	}
}

bool drawer_blur(const void *px, int pitch, int w, int h, int div, int radius, int keep, uint32_t *out)
{
	int sw = w / div, sh = h / div, x, y, i, j, pass;
	uint32_t *tmp;

	if (sw < 1 || sh < 1 || !(tmp = malloc((size_t)sw * (size_t)sh * sizeof *tmp))) return false;
	for (y = 0; y < sh; y++)
		for (x = 0; x < sw; x++) {
			unsigned a = 0, b = 0, c = 0, n = (unsigned)(div * div) * 256u;

			for (j = 0; j < div; j++) {
				const uint32_t *row = (const uint32_t *)(const void *)
				                      ((const uint8_t *)px + (size_t)(y * div + j) * (size_t)pitch) + x * div;

				for (i = 0; i < div; i++) {
					a += row[i] & 255;
					b += row[i] >> 8 & 255;
					c += row[i] >> 16 & 255;
				}
			}
			out[y * sw + x] = 0xFF000000u | c * (unsigned)keep / n << 16 | b * (unsigned)keep / n << 8 |
			                  a * (unsigned)keep / n;
		}
	/* three boxes are near enough a lens's own blur */
	for (pass = 0; pass < 3; pass++) {
		for (y = 0; y < sh; y++) box(out + y * sw, tmp + y * sw, sw, 1, radius);
		for (x = 0; x < sw; x++) box(tmp + x, out + x, sh, sw, radius);
	}
	free(tmp);
	return true;
}

#if defined(__GNUC__) && !defined(__clang__)
__attribute__((optimize("O3")))      /* four pixels at a time, which -O2 may not */
#endif
static void between(uint32_t *restrict out, const uint32_t *restrict a, const uint32_t *restrict b, int n, uint32_t t)
{
	const uint32_t s = 256 - t;
	int i;

	for (i = 0; i < n; i++)
		out[i] = 0xFF000000u |
		         ((((a[i] & 0x00FF00FFu) * s + (b[i] & 0x00FF00FFu) * t) >> 8) & 0x00FF00FFu) |
		         ((((a[i] >> 8 & 0xFFu) * s + (b[i] >> 8 & 0xFFu) * t)) & 0x0000FF00u);
}

void drawer_between(uint32_t *out, int pitch, const uint32_t *a, const uint32_t *b, int w, int h, int t,
                    int x0, int y0, int x1, int y1)
{
	int y, k;

	if (x0 < 0) x0 = 0;
	if (x1 > w) x1 = w;
	for (y = 0; y < h; y++, a += w, b += w, out = (uint32_t *)(void *)((uint8_t *)out + pitch)) {
		const bool over = y >= y0 && y < y1 && x1 > x0;
		const int from[2] = { 0, over ? x1 : w }, to[2] = { over ? x0 : w, w };

		for (k = 0; k < 2; k++) {
			const int n = to[k] - from[k];

			if (n <= 0) continue;
			if (t <= 0 || t >= 256) memcpy(out + from[k], (t <= 0 ? a : b) + from[k], (size_t)n * sizeof *out);
			else between(out + from[k], a + from[k], b + from[k], n, (uint32_t)t);
		}
	}
}

#if defined(__GNUC__) && !defined(__clang__)
__attribute__((optimize("O3")))
#endif
static void over(uint32_t *restrict out, const uint32_t *restrict p, const uint32_t *restrict g, int n)
{
	int i;

	for (i = 0; i < n; i++) {
		const uint32_t s = 255 - (p[i] >> 24), t = s + (s >> 7);      /* of 256: none of it is none */
		const uint32_t rb = (((g[i] & 0x00FF00FFu) * t) >> 8 & 0x00FF00FFu) + (p[i] & 0x00FF00FFu);
		const uint32_t gr = ((g[i] >> 8 & 0xFFu) * t >> 8) + (p[i] >> 8 & 0xFFu);
		/* rounding can take one past the top: held there */
		const uint32_t r = rb >> 16, b = rb & 0xFFFFu;

		out[i] = 0xFF000000u | (r > 255 ? 255 : r) << 16 | (gr > 255 ? 255 : gr) << 8 | (b > 255 ? 255 : b);
	}
}

void drawer_over(uint32_t *out, int opitch, const uint32_t *page, int ppitch, const uint32_t *ground, int gpitch,
                 int w, int h)
{
	int y;

	for (y = 0; y < h; y++) {
		over(out, page, ground, w);
		out = (uint32_t *)(void *)((uint8_t *)out + opitch);
		page = (const uint32_t *)(const void *)((const uint8_t *)page + ppitch);
		ground = (const uint32_t *)(const void *)((const uint8_t *)ground + gpitch);
	}
}
