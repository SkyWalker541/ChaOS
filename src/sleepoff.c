/* SPDX-License-Identifier: GPL-3.0-or-later */
/* See sleepoff.h. */
#include "sleepoff.h"

void sleepoff_arm(sleepoff *s, unsigned now)
{
	s->due = now + SLEEPOFF_MS;
	s->armed = true;
}

void sleepoff_cancel(sleepoff *s) { s->armed = false; }

sleepoff_act sleepoff_step(sleepoff *s, unsigned now, bool touched, bool playing, bool resuming)
{
	int past;

	if (!s->armed) return SO_NONE;
	if (touched) { s->armed = false; return SO_CALLED_OFF; }
	past = (int)(now - s->due);
	if (past < 0) return SO_NONE;
	s->armed = false;
	if (past > SLEEPOFF_LATE_MS) return SO_LATE;
	if (playing || resuming) return SO_CALLED_OFF;
	return SO_POWER_OFF;
}
