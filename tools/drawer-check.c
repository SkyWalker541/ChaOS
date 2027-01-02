/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: Muse's and Lore's drawer, the parts with no screen (src/drawer.c):
 * the blur behind it and the mix of two pictures. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "drawer.h"

static int fails;
#define ck(c, w) do { if (!(c)) { fails++; printf("  FAIL %s\n", w); } } while (0)

int main(void)
{
	static uint32_t px[64 * 48], out[16 * 12];
	int i, x, y, up = 1;

	/* one color stays that color, darkened, its edges too */
	for (i = 0; i < 64 * 48; i++) px[i] = 0x00804020u;
	ck(drawer_blur(px, 64 * 4, 64, 48, 4, 3, 128, out), "blurred");
	for (i = 0; i < 16 * 12; i++) if (out[i] != 0xFF402010u) break;
	ck(i == 16 * 12, "one color stays itself, half as bright, opaque, to the edges");
	/* a hard edge becomes a slope, and nothing leaks between the colors */
	for (y = 0; y < 48; y++) for (x = 0; x < 64; x++) px[y * 64 + x] = x < 32 ? 0u : 0x000000FFu;
	ck(drawer_blur(px, 64 * 4, 64, 48, 4, 2, 256, out), "blurred");
	for (x = 1; x < 16; x++) if ((out[5 * 16 + x] & 255) < (out[5 * 16 + x - 1] & 255)) up = 0;
	ck(up && (out[5 * 16 + 7] & 255) > 40 && (out[5 * 16 + 8] & 255) < 215, "an edge becomes a slope");
	ck(!(out[5 * 16 + 8] & 0xFFFF00u), "in its own color");

	/* and a see-through page over it: clear shows all of the ground, solid none
	 * of it, and half is half, its own color in it once */
	{
		const uint32_t page[4] = { 0x00000000u, 0xFF112233u, 0x80402010u, 0xFFFFFFFFu };
		const uint32_t ground[4] = { 0xFF8090A0u, 0xFF8090A0u, 0xFF808080u, 0xFFFFFFFFu };
		uint32_t o[4];

		drawer_over(o, 16, page, 16, ground, 16, 4, 1);
		ck(o[0] == 0xFF8090A0u && o[1] == 0xFF112233u && o[3] == 0xFFFFFFFFu, "clear is the ground, solid the page");
		ck(abs((int)(o[2] >> 16 & 255) - 0x80) <= 1 && abs((int)(o[2] >> 8 & 255) - 0x60) <= 1 && abs((int)(o[2] & 255) - 0x50) <= 1, "half is half");
	}
	/* Dreamcast's: between two pictures, but where the page goes over them */
	{
		static uint32_t a[64 * 48], b[64 * 48], o[70 * 48];
		int t, wrong = 0;

		for (i = 0; i < 64 * 48; i++) {
			a[i] = 0xFF000000u | (uint32_t)i * 2654435761u >> 8;
			b[i] = 0xFF000000u | (uint32_t)i * 40503u;
		}
		for (t = 0; t <= 256; t += 32) {
			for (i = 0; i < 70 * 48; i++) o[i] = 7;
			drawer_between(o, 70 * 4, a, b, 64, 48, t, 5, 4, 50, 20);
			for (y = 0; y < 48; y++) for (x = 0; x < 70; x++) {
				uint32_t p = a[y * 64 + x % 64], q = b[y * 64 + x % 64], want = 0xFF000000u;

				for (i = 0; i < 24; i += 8)
					want |= ((p >> i & 255) * (uint32_t)(256 - t) + (q >> i & 255) * (uint32_t)t) >> 8 << i;
				if (x >= 64 || (y >= 4 && y < 20 && x >= 5 && x < 50)) want = 7;
				if (o[y * 70 + x] != want) wrong++;
			}
		}
		ck(!wrong, "the game and its blur mixed, the page's own place and the lines' ends left alone");
		/* sliding in from above the screen: its rows start before the first */
		drawer_between(o, 70 * 4, a, b, 64, 48, 256, -3, -30, 80, 2);
		ck(o[70 * 2] == b[64 * 2], "a page part way in from above");
	}

	if (fails) { printf("drawer: %d failed\n", fails); return 1; }
	printf("ok: the drawer's blur is true, and its mix\n");
	return 0;
}
