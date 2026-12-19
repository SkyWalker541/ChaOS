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
	/* ChaOS: held, nothing: the d-pad's Left and Right seek, so a hold no
	 * longer does (the maintainer, 2026-12-19); one skip when it is let go,
	 * however long, and never one a pass (the race this was made for) */
	(void)now;
	if (down) return SHO_NONE;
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
