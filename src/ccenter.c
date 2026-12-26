/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: Control Center - see ccenter.h */
#include "ccenter.h"

void cc_slider_begin(cc_slider *s, bool down) { s->wait_up = down; }

bool cc_slider_step(cc_slider *s, bool down, bool can)
{
	if (!down) { s->wait_up = false; return false; }
	return can && !s->wait_up;
}

void cc_slider_shut(cc_slider *s) { s->wait_up = true; }

void cc_focus_row(cc_focus *f, int d, bool music)
{
	int first = music ? CC_ROW_MUSIC : CC_ROW_BRIGHT;

	f->row += d;
	if (f->row < first) f->row = first;
	if (f->row > CC_ROW_BUTTONS) f->row = CC_ROW_BUTTONS;
}

void cc_focus_side(cc_focus *f, int d)
{
	int *at = f->row == CC_ROW_MUSIC ? &f->music : f->row == CC_ROW_BUTTONS ? &f->button : 0;
	int last = f->row == CC_ROW_MUSIC ? 2 : CC_BUTTONS - 1;

	if (!at) return;
	*at += d;
	if (*at < 0) *at = 0;
	if (*at > last) *at = last;
}

int cc_air_begin(bool wifi, bool bt)
{
	return CC_AIR_ON | (wifi ? CC_AIR_WIFI : 0) | (bt ? CC_AIR_BT : 0);
}

bool cc_air_still(int air, bool wifi, bool bt) { return (air & CC_AIR_ON) && !wifi && !bt; }

int cc_mute_key(cc_mute_keys *k, int key, bool down, bool muted)
{
	bool *at = key == CC_KEY_UP ? &k->up : &k->dn;

	if (key == CC_KEY_MENU) { k->menu = down; return CC_MUTE_NONE; }
	if (down && k->menu) { *at = k->alone = false; return CC_MUTE_NONE; }
	*at = down;
	if (down) {
		if (k->up && k->dn) { k->alone = false; return CC_MUTE_TURN; }
		k->alone = muted;
	} else if (k->alone && !k->up && !k->dn) {
		k->alone = false;
		return CC_MUTE_OFF;
	}
	return CC_MUTE_NONE;
}
