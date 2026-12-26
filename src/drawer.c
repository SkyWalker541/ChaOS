/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdlib.h>
#include <string.h>

#include "drawer.h"

void drawer_slider_failed(drawer_slider *s) { s->wait_up = true; }

bool drawer_slider_step(drawer_slider *s, bool down)
{
	if (!down) { s->wait_up = false; return false; }
	return !s->wait_up;
}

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

int mute_key(mute_keys *k, int key, bool down, bool muted)
{
	bool *at = key == MUTEK_UP ? &k->up : &k->dn;

	if (key == MUTEK_MENU) { k->menu = down; return MUTEK_NONE; }
	if (down && k->menu) { *at = k->alone = false; return MUTEK_NONE; }
	*at = down;
	if (down) {
		if (k->up && k->dn) { k->alone = false; return MUTEK_TURN; }
		k->alone = muted;
	} else if (k->alone && !k->up && !k->dn) {
		k->alone = false;
		return MUTEK_OFF;
	}
	return MUTEK_NONE;
}
