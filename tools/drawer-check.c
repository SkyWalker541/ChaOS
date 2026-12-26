/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: Muse's and Lore's drawer, the parts with no screen (src/drawer.c):
 * when the slider opens it, the blur behind it, and mute's two keys. */
#include <stdio.h>
#include <string.h>

#include "drawer.h"

static int fails;
#define ck(c, w) do { if (!(c)) { fails++; printf("  FAIL %s\n", w); } } while (0)

int main(void)
{
	drawer_slider s = { false };
	static uint32_t px[64 * 48], out[16 * 12];
	int i, x, y, up = 1;

	ck(!drawer_slider_step(&s, false), "up: shut");
	ck(drawer_slider_step(&s, true), "down: open");
	ck(drawer_slider_step(&s, true), "for as long as it is down");
	drawer_slider_failed(&s);
	ck(!drawer_slider_step(&s, true), "it couldn't be: not asked over and over");
	ck(!drawer_slider_step(&s, false) && drawer_slider_step(&s, true), "until the switch has been up");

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

	{
		mute_keys k = { 0 };

		ck(mute_key(&k, MUTEK_UP, true, false) == MUTEK_NONE && mute_key(&k, MUTEK_DOWN, true, false) == MUTEK_TURN,
		   "both volume keys: mute");
		ck(!mute_key(&k, MUTEK_UP, false, true) && !mute_key(&k, MUTEK_DOWN, false, true), "letting go of them leaves it");
		ck(!mute_key(&k, MUTEK_DOWN, true, true) && mute_key(&k, MUTEK_DOWN, false, true) == MUTEK_OFF, "one alone: the sound back");
		ck(!mute_key(&k, MUTEK_DOWN, true, false) && !mute_key(&k, MUTEK_DOWN, false, false), "and nothing when it wasn't muted");
		/* MENU and a volume key are brightness: that turned the sound on */
		mute_key(&k, MUTEK_MENU, true, true);
		ck(!mute_key(&k, MUTEK_UP, true, true) && !mute_key(&k, MUTEK_DOWN, true, true) &&
		   !mute_key(&k, MUTEK_UP, false, true) && !mute_key(&k, MUTEK_DOWN, false, true), "with MENU, brightness: still muted");
	}
	if (fails) { printf("drawer: %d failed\n", fails); return 1; }
	printf("ok: the drawer opens when it should, the blur is true, and mute's keys work\n");
	return 0;
}
