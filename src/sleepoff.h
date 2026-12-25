/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CHAOS_SLEEPOFF_H
#define CHAOS_SLEEPOFF_H

#include <stdbool.h>

/* ChaOS: THE SLEEP TIMER'S POWER OFF (the maintainer, 2026-12-19: it pauses,
 * then the Brick turns off, its place kept, whatever Auto Off is set to, as
 * an iPod went to sleep).
 *
 * Armed when the timer's pause is sent; SLEEPOFF_MS later the Brick powers
 * off unless, in between, someone was there: a button that counts (the
 * caller says which; locked, only the ones a hand means), or at the end the
 * music playing again or a resume sent and not yet answered. The playing
 * state isn't asked before the end: the pause is only sent when this is
 * armed, and the daemon's answer comes frames later, so asking at once saw
 * the music still playing and called every power off off (the separate
 * review, 2026-12-19).
 *
 * Armed during a game it never is (the caller's job): a game's end isn't a
 * moment to power off. One more than SLEEPOFF_LATE_MS past its end - a
 * screen that blocked - it is called off rather than fired late, the safe
 * way: the Brick stays on, paused, and Auto Off has it.
 *
 * Pure: the time and what the caller saw handed in, so tools/sleepoff-check.c
 * can walk it. */

#define SLEEPOFF_MS      3000
#define SLEEPOFF_LATE_MS 5000

typedef enum { SO_NONE, SO_POWER_OFF, SO_CALLED_OFF, SO_LATE } sleepoff_act;

typedef struct { unsigned due; bool armed; } sleepoff;

void sleepoff_arm(sleepoff *s, unsigned now);
void sleepoff_cancel(sleepoff *s);
/* One pass of a screen that can power off: `touched` a button that counts,
 * `playing` the music playing as last answered, `resuming` a play sent and
 * not yet answered */
sleepoff_act sleepoff_step(sleepoff *s, unsigned now, bool touched, bool playing, bool resuming);

#endif
