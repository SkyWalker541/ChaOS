/* SPDX-License-Identifier: GPL-3.0-or-later */
/* See shoulder.h. */
#include "shoulder.h"

shoulder_act shoulder_step(shoulder_state *st, bool pressed, bool down,
                           unsigned down_since, unsigned now)
{
	if (pressed) {
		st->since = down_since;
		st->seeking = false;
		/* a press and its release in one pass is let go below */
		if (down) return SHO_NONE;
	}
	if (down) {
		if (!st->since || st->since != down_since) return SHO_NONE;
		if (now - st->since < SHOULDER_HOLD_MS) return SHO_NONE;
		if (st->seeking && now - st->last_seek < SHOULDER_SEEK_MS) return SHO_NONE;
		st->seeking = true;
		st->last_seek = now;
		return SHO_SEEK;
	}
	/* let go: a tap, unless it held long enough to seek */
	if (st->since && st->since == down_since) {
		bool tap = !st->seeking;

		st->since = 0;
		st->seeking = false;
		return tap ? SHO_TAP : SHO_NONE;
	}
	st->since = 0;
	st->seeking = false;
	return SHO_NONE;
}
