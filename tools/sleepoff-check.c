/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: check-sleepoff. The Sleep Timer's power off (src/sleepoff.h). What
 * broke: it was called off in the very pass that armed it, the music still
 * "playing" until the daemon answered the pause, so it never powered off
 * (the separate review, 2026-12-19). */
#include "../src/sleepoff.h"

#include <stdio.h>

static int bad;
#define CK(c, what) do { if (c) printf("  ok  %s\n", what); else { printf("  FAIL %s\n", what); bad++; } } while (0)

int main(void)
{
	sleepoff s = { 0 };
	unsigned t = 1000, k;
	sleepoff_act a = SO_NONE;

	printf("check-sleepoff\n");
	CK(sleepoff_step(&s, t, false, false, false) == SO_NONE, "not armed: nothing");

	/* armed, the music still playing as last answered: the same pass and
	 * the frames after, until the pause is answered */
	sleepoff_arm(&s, t);
	CK(sleepoff_step(&s, t, false, true, false) == SO_NONE, "the pass that arms it, music still playing: kept");
	for (k = 16; k < 400; k += 16) a = sleepoff_step(&s, t + k, false, true, false);
	CK(a == SO_NONE && s.armed, "the pause not answered yet: kept");
	for (; k < SLEEPOFF_MS; k += 16) a = sleepoff_step(&s, t + k, false, false, false);
	CK(a == SO_NONE && s.armed, "paused, before its three seconds: kept");
	a = sleepoff_step(&s, t + SLEEPOFF_MS, false, false, false);
	CK(a == SO_POWER_OFF && !s.armed, "paused, three seconds: off");

	/* a button: someone there */
	sleepoff_arm(&s, t);
	CK(sleepoff_step(&s, t + 1000, true, false, false) == SO_CALLED_OFF, "a button: called off");
	CK(sleepoff_step(&s, t + SLEEPOFF_MS, false, false, false) == SO_NONE, "and stays off");

	/* playing again at the end, or a play on its way */
	sleepoff_arm(&s, t);
	CK(sleepoff_step(&s, t + SLEEPOFF_MS, false, true, false) == SO_CALLED_OFF, "playing again: called off");
	sleepoff_arm(&s, t);
	CK(sleepoff_step(&s, t + SLEEPOFF_MS, false, false, true) == SO_CALLED_OFF, "a headset's play on its way: called off");

	/* a screen that blocked past it: on, not late */
	sleepoff_arm(&s, t);
	CK(sleepoff_step(&s, t + SLEEPOFF_MS + SLEEPOFF_LATE_MS + 1, false, false, false) == SO_LATE,
	   "long past its time: left on");

	/* the clock wrapping */
	sleepoff_arm(&s, 0xFFFFF000u);
	CK(sleepoff_step(&s, 0xFFFFF000u + 100, false, false, false) == SO_NONE, "across the wrap: kept");
	CK(sleepoff_step(&s, 0xFFFFF000u + SLEEPOFF_MS, false, false, false) == SO_POWER_OFF, "across the wrap: off");

	printf(bad ? "check-sleepoff: %d FAILED\n" : "ok: the Sleep Timer pauses, then powers off unless someone is there\n", bad);
	return bad != 0;
}
