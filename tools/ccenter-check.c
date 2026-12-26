/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: Control Center's own rules (src/ccenter.c): when the slider opens it,
 * and where the d-pad goes. */
#include <stdio.h>
#include "ccenter.h"

static int fails;
#define ck(c, w) do { if (!(c)) { fails++; printf("  FAIL %s\n", w); } } while (0)

int main(void)
{
	cc_slider s;
	cc_focus f = { CC_ROW_BUTTONS, CC_WIFI, 1 };
	int i, m, a;

	cc_slider_begin(&s, false);
	ck(!cc_slider_step(&s, false, true), "up: shut");
	ck(cc_slider_step(&s, true, true), "down: open");
	cc_slider_begin(&s, true);
	ck(!cc_slider_step(&s, true, true), "down as ChaOS starts: shut");
	ck(!cc_slider_step(&s, false, true) && cc_slider_step(&s, true, true), "until it has been up");
	ck(!cc_slider_step(&s, false, true) && !cc_slider_step(&s, true, false) && cc_slider_step(&s, true, true),
	   "down in the middle of an update: open as it ends");
	cc_slider_shut(&s);
	ck(!cc_slider_step(&s, true, true), "B with the switch down: shut");
	ck(!cc_slider_step(&s, false, false) && cc_slider_step(&s, true, true), "and up seen where it can't open counts");

	for (m = 0; m <= 1; m++) {
		f = (cc_focus){ CC_ROW_BUTTONS, CC_DND, 1 };
		for (i = 0; i < 9; i++) cc_focus_row(&f, -1, m);
		ck(f.row == (m ? CC_ROW_MUSIC : CC_ROW_BRIGHT), "Up stops at the first row there is");
		for (i = 0; i < 9; i++) cc_focus_side(&f, 1);
		ck(m ? f.music == 2 : f.music == 1, "Left and Right choose on the music, and nothing on a bar");
		for (i = 0; i < 9; i++) cc_focus_row(&f, 1, m);
		ck(f.row == CC_ROW_BUTTONS && f.button == CC_DND, "Down is back on the button left");
	}
	for (i = 0; i < 30; i++) { cc_focus_side(&f, 1); ck(f.button >= 0 && f.button < CC_BUTTONS, "in the row"); }
	ck(f.button == CC_LOCK, "the right end is Lock Screen, and holding Right doesn't go round to it");
	for (i = 0; i < 30; i++) cc_focus_side(&f, -1);
	ck(f.button == CC_WIFI, "the left end is Wi-Fi");

	a = cc_air_begin(true, false);
	ck((a & CC_AIR_WIFI) && !(a & CC_AIR_BT), "what was on is remembered");
	ck(cc_air_still(a, false, false) && !cc_air_still(a, true, false) && !cc_air_still(a, false, true),
	   "a radio turned on ends Airplane Mode");
	ck(cc_air_still(cc_air_begin(false, false), false, false), "with both off already, still on");
	{
		cc_mute_keys k = { 0 };

		ck(cc_mute_key(&k, CC_KEY_UP, true, false) == CC_MUTE_NONE && cc_mute_key(&k, CC_KEY_DOWN, true, false) == CC_MUTE_TURN,
		   "both volume keys: mute");
		ck(!cc_mute_key(&k, CC_KEY_UP, false, true) && !cc_mute_key(&k, CC_KEY_DOWN, false, true), "letting go of them leaves it");
		ck(!cc_mute_key(&k, CC_KEY_DOWN, true, true) && cc_mute_key(&k, CC_KEY_DOWN, false, true) == CC_MUTE_OFF, "one alone: the sound back");
		ck(!cc_mute_key(&k, CC_KEY_DOWN, true, false) && !cc_mute_key(&k, CC_KEY_DOWN, false, false), "and nothing when it wasn't muted");
		/* MENU and a volume key are brightness: that turned the sound on */
		cc_mute_key(&k, CC_KEY_MENU, true, true);
		ck(!cc_mute_key(&k, CC_KEY_UP, true, true) && !cc_mute_key(&k, CC_KEY_DOWN, true, true) &&
		   !cc_mute_key(&k, CC_KEY_UP, false, true) && !cc_mute_key(&k, CC_KEY_DOWN, false, true), "with MENU, brightness: still muted");
	}
	if (fails) { printf("control center: %d failed\n", fails); return 1; }
	printf("ok: Control Center opens and moves as it should\n");
	return 0;
}
