/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdlib.h>
#include <string.h>

#include "drawer.h"

/* A pixel's channels side by side, worked on together */
typedef uint32_t four_u __attribute__((vector_size(16)));
typedef uint8_t  four_b __attribute__((vector_size(4)));

static inline four_u apart(uint32_t p) { return __builtin_convertvector((four_b)p, four_u); }
static inline uint32_t together(four_u v) { return (uint32_t)__builtin_convertvector(v, four_b) | 0xFF000000u; }

/* A sum of `size` of them, divided and rounded: by multiplying, exact for these */
#define OVER(size) (((1u << 20) + (unsigned)(size) - 1) / (unsigned)(size))
static inline uint32_t mean(four_u sum, unsigned half, unsigned over) { return together(((sum + half) * over) >> 20); }

/* A box blur along a row of `n`, the ends held */
static void box_along(const uint32_t *in, uint32_t *out, int n, int radius)
{
	const int size = 2 * radius + 1;
	const unsigned half = (unsigned)size / 2, by = OVER(size);
	four_u sum = { 0 };
	int i;

	for (i = -radius; i <= radius; i++) sum += apart(in[i < 0 ? 0 : i >= n ? n - 1 : i]);
	for (i = 0; i < n; i++) {
		const int gone = i - radius, next = i + radius + 1;

		out[i] = mean(sum, half, by);
		sum += apart(in[next >= n ? n - 1 : next]) - apart(in[gone < 0 ? 0 : gone]);
	}
}

/* The same down every column, a row at a time: as the memory lies. `sums` is a row */
static void box_down(const uint32_t *in, uint32_t *out, int w, int h, int radius, four_u *sums)
{
	const int size = 2 * radius + 1;
	const unsigned half = (unsigned)size / 2, by = OVER(size);
	int x, y, i;

	memset(sums, 0, (size_t)w * sizeof *sums);
	for (i = -radius; i <= radius; i++) {
		const uint32_t *row = in + (size_t)(i < 0 ? 0 : i >= h ? h - 1 : i) * (size_t)w;

		for (x = 0; x < w; x++) sums[x] += apart(row[x]);
	}
	for (y = 0; y < h; y++) {
		const int gone = y - radius, next = y + radius + 1;
		const uint32_t *add = in + (size_t)(next >= h ? h - 1 : next) * (size_t)w, *sub = in + (size_t)(gone < 0 ? 0 : gone) * (size_t)w;

		for (x = 0; x < w; x++) {
			*out++ = mean(sums[x], half, by);
			sums[x] += apart(add[x]) - apart(sub[x]);
		}
	}
}

bool drawer_blur(const void *px, int pitch, int w, int h, int div, int radius, int keep, uint32_t *out)
{
	int sw = w / div, sh = h / div, x, y, i, j, pass;
	uint32_t *tmp;
	four_u *sums;

	if (sw < 1 || sh < 1 || posix_memalign((void **)&sums, sizeof *sums, (size_t)sw * sizeof *sums)) return false;
	if (!(tmp = malloc((size_t)sw * (size_t)sh * sizeof *tmp))) { free(sums); return false; }
	for (y = 0; y < sh; y++)
		for (x = 0; x < sw; x++) {
			unsigned ac = 0, b = 0, a, c, n = (unsigned)(div * div) * 256u;

			/* two channels in each: sixteen bits hold the sum of up to 256 */
			for (j = 0; j < div; j++) {
				const uint32_t *row = (const uint32_t *)(const void *)
				                      ((const uint8_t *)px + (size_t)(y * div + j) * (size_t)pitch) + x * div;

				for (i = 0; i < div; i++) {
					ac += row[i] & 0x00FF00FFu;
					b += row[i] >> 8 & 255;
				}
			}
			a = ac & 0xFFFF;
			c = ac >> 16;
			out[y * sw + x] = n == 4096 ? 0xFF000000u | c * (unsigned)keep >> 12 << 16 | b * (unsigned)keep >> 12 << 8 | a * (unsigned)keep >> 12
			                            : 0xFF000000u | c * (unsigned)keep / n << 16 | b * (unsigned)keep / n << 8 | a * (unsigned)keep / n;
		}
	/* three boxes are near enough a lens's own blur */
	for (pass = 0; pass < 3; pass++) {
		for (y = 0; y < sh; y++) box_along(out + y * sw, tmp + y * sw, sw, radius);
		box_down(tmp, out, sw, sh, radius, sums);
	}
	free(sums);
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
