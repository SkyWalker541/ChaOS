/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CHAOS_SHOULDER_H
#define CHAOS_SHOULDER_H

#include <stdbool.h>

/* ChaOS: L1 AND R1 ON MUSE'S AND LORE'S SCREENS. A tap skips, on its release;
 * held SHOULDER_HOLD_MS they seek instead, a step every SHOULDER_SEEK_MS (the
 * d-pad's repeat), and a hold never skips as well. The maintainer's call,
 * 2026-12-18.
 *
 * Until 2.9.2-test a held shoulder repeated the skip after 300 ms every
 * 90 ms, about eleven tracks or chapters a second, a book's place written
 * wherever it stopped: a shoulder pressed in a pocket lost the place (the
 * iPod audit, 2026-12-18).
 *
 * A press is followed only from its own start: one already down when a screen
 * cleared its input (its down_since back to 0) is ignored until let go, so a
 * release carried over from the screen before is never a skip.
 *
 * Pure: the button's state and the time handed in, so tools/shoulder-check.c
 * can walk it through every case. */

#define SHOULDER_HOLD_MS 500
#define SHOULDER_SEEK_MS 90

typedef enum { SHO_NONE, SHO_TAP, SHO_SEEK } shoulder_act;

typedef struct {
	unsigned since;      /* the followed press's down_since, 0 for none */
	unsigned last_seek;  /* when the last seek step went */
	bool     seeking;
} shoulder_state;

/* One pass: the button's pressed (this pass), down and down_since as the
 * input layer has them, and the time now, in the same clock */
shoulder_act shoulder_step(shoulder_state *st, bool pressed, bool down,
                           unsigned down_since, unsigned now);

#endif
