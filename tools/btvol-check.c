/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Who turns a headset down (src/btvol.h). What broke: one that takes no volume
 * over Bluetooth (a player's Astro A50, 2026-12-31) played at full, mute too,
 * as the level went to the headset alone. */
#include "btvol.h"
#include "bt.h"
#include "volrungs.h"

#include <stdio.h>
#include <string.h>

int main(void)
{
	char n[64];
	int bad = 0;

#define CK(c, m) do { if (!(c)) { printf("FAIL: %s\n", m); bad = 1; } } while (0)
	CK(btvol_mode(false, "") == -1, "moved before it is known");
	CK(btvol_mode(false, "has\n") == 0, "a headset with a volume of its own is turned down twice");
	CK(btvol_mode(false, "none\n") == 1, "one without is left at full");
	CK(btvol_mode(true, "") == 1 && btvol_mode(true, "has\n") == 1 && btvol_mode(true, "none\n") == 1,
	   "Volume Fix isn't the player's word");
	bt_pcm_name("C0:86:B3:A7:48:7F", n, sizeof n);
	CK(!strcmp(n, "bt_C0_86_B3_A7_48_7F"), "the headset's PCM name");
	/* The quiet rungs for everyone (2.9.7-test): a card keeps its loudness,
	 * once, and a headset hears each of the 20 as it did */
	CK(vol_widen(10, false, 8) == 18 && vol_widen(0, false, 8) == 0 && vol_widen(20, false, 8) == 28 &&
	   vol_widen(18, true, 8) == 18 && vol_widen(-1, false, 8) == -1, "a saved level");
	{
		int i, v, h;

		for (i = 1; i <= 20; i++) CK(vol_to_bt(i + 8, 28, 20) == (i * 127 + 10) / 20, "one of the 20 moved in a headset");
		for (i = 1; i <= 28; i++) {
			CK(vol_to_bt(i, 28, 20) >= vol_to_bt(i - 1, 28, 20) && vol_to_bt(i, 28, 20) > 0, "a step up is quieter, or silence");
			CK(vol_from_bt(vol_to_bt(i, 28, 20), 28, 20, i) == i, "a level echoed by the headset moves it");
			CK(i > 20 || vol_to_bt(i, 20, 20) == (i * 127 + 10) / 20, "a ladder without them");
		}
		CK(vol_to_bt(0, 28, 20) == 0 && vol_to_bt(28, 28, 20) == 127 && vol_to_bt(8, 28, 20) < vol_to_bt(9, 28, 20) + 1, "the ends");
		for (v = 0; v <= 127; v++)
			for (h = 0; h <= 28; h++) {
				int w = vol_from_bt(v, 28, 20, h);

				CK(w >= 0 && w <= 28 && (v == 0) == (w == 0), "a headset's own button");
			}
	}
	if (!bad) printf("ok: a headset that takes no volume is turned down by ChaOS\n");
	return bad;
}
