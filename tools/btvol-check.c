/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Who turns a headset down (src/btvol.h). What broke: one that takes no volume
 * over Bluetooth (a player's Astro A50, 2026-12-31) played at full, mute too,
 * as the level went to the headset alone. */
#include "btvol.h"
#include "bt.h"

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
	if (!bad) printf("ok: a headset that takes no volume is turned down by ChaOS\n");
	return bad;
}
