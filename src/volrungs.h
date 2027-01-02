/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: the volume's rungs, 28 and silence (the maintainer, 2026-12-31): the
 * 20 TortOS has, and under them the 8 that were Whisper Mode's, each as wide.
 * The top is where it was. No SDL, for tools/btvol-check.c. */
#ifndef CHAOS_VOLRUNGS_H
#define CHAOS_VOLRUNGS_H

#include <stdbool.h>

/* A card's saved rung, from a ladder without the quiet ones: the same
 * loudness, silence still silence. Once: "volume.night" is 1 from then on, as
 * it is on a card that had Whisper Mode, whose rung counts them already. */
static inline int vol_widen(int saved, bool wide, int extra)
{
	return wide || saved <= 0 ? saved : saved + extra;
}

/* A rung as a Bluetooth headset's own 0 to 127. The headset has its own curve
 * and a level was always its share of 20, so the 20 stay where they were, and
 * the quiet ones share what is under the first: 18 of 28 as 64% would have
 * been louder than the 10 of 20 it is. Never 0, silence, for a rung. */
static inline int vol_to_bt(int level, int max, int plain)
{
	int extra = max - plain, v;

	if (level <= 0) return 0;
	if (level > max) level = max;
	if (extra <= 0) return (level * 127 + max / 2) / max;
	if (level > extra) return ((level - extra) * 127 + plain / 2) / plain;
	v = ((127 + plain / 2) / plain * level + (extra + 1) / 2) / (extra + 1);
	return v > 0 ? v : 1;
}

/* And back, for a headset's own buttons: the rung nearest what it says, `have`
 * when that is as near, as two quiet rungs can be one number there */
static inline int vol_from_bt(int v, int max, int plain, int have)
{
	int i, best = 0, off = 1000;

	if (v <= 0) return 0;
	for (i = 1; i <= max; i++) {
		int d = vol_to_bt(i, max, plain) - v;

		if (d < 0) d = -d;
		if (d < off || (d == off && i == have)) { off = d; best = i; }
	}
	return best;
}

#endif
