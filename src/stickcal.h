/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: Calibrate Sticks' steps (main.c, sticks_screen), without the screen,
 * for tools/stickcal-check.c.
 *
 * Every step waits for a button (the maintainer, 2026-12-31): a stick held
 * for 0.6 s used to move to the next step by itself, and that step began with
 * the same stick still pushed the old way, so it took "right" from the "up"
 * that was still held. A thumb is on the stick, so A isn't the only one: L1
 * or R1, under the first fingers, do the same.
 *
 * A press with the stick not pushed far enough, or still pushed along the
 * axis that was up, stays on the step and says so. */
#ifndef CHAOS_STICKCAL_H
#define CHAOS_STICKCAL_H

#include <stdbool.h>
#include <stdlib.h>

enum { STK_REST, STK_LUP, STK_LRIGHT, STK_RUP, STK_RRIGHT, STK_EDGES, STK_DONE };
/* Raw counts from rest that are a push, not the stick settling: rest wanders
 * by tens, and a full push is hundreds at least (about 850 on a Brick Pro) */
#define STK_PUSHED 300

typedef enum { STK_SAY_NONE, STK_SAY_FURTHER, STK_SAY_SAME, STK_SAY_EDGES } stk_say;
typedef struct { int idx, neg, mid, pos; } stk_axis;   /* lx, ly, rx, ry, as plat_stick_cal */
typedef struct {
	int step;
	int mid[4], lo[4], hi[4], push[4];
	stk_axis live[4];   /* as found so far: what the screen draws by */
	stk_say say;        /* why the last press stayed where it was */
} stk_state;

static inline bool stk_is_push(int step) { return step >= STK_LUP && step <= STK_RRIGHT; }

/* The raw axis of this step's stick that is furthest from rest, how far */
static inline int stk_furthest(const stk_state *s, const int raw[4], int *far)
{
	int base = s->step <= STK_LRIGHT ? 0 : 2;
	int d0 = abs(raw[base] - s->mid[base]), d1 = abs(raw[base + 1] - s->mid[base + 1]);

	*far = d1 > d0 ? d1 : d0;
	return d1 > d0 ? base + 1 : base;
}

/* Pushed far enough, the way this step asks as far as can be told: a press
 * now is taken */
static inline bool stk_ready(const stk_state *s, const int raw[4])
{
	int far, best;

	if (!stk_is_push(s->step)) return false;
	best = stk_furthest(s, raw, &far);
	if (far <= STK_PUSHED) return false;
	/* right after up: up's axis is taken */
	return (s->step != STK_LRIGHT || best != s->live[1].idx) &&
	       (s->step != STK_RRIGHT || best != s->live[3].idx);
}

/* Every pass, pressed or not: how far round the edges */
static inline void stk_track(stk_state *s, const int raw[4])
{
	int i;

	if (s->step != STK_EDGES) return;
	for (i = 0; i < 4; i++) {
		if (raw[i] < s->lo[i]) s->lo[i] = raw[i];
		if (raw[i] > s->hi[i]) s->hi[i] = raw[i];
	}
}

/* B: a step back; false from the first (and from Done), the way out */
static inline bool stk_back(stk_state *s)
{
	s->say = STK_SAY_NONE;
	if (s->step == STK_REST || s->step == STK_DONE) return false;
	s->step--;
	return true;
}

/* The button. True when the last step is done and `live` is to be saved. */
static inline bool stk_press(stk_state *s, const int raw[4])
{
	int i;

	s->say = STK_SAY_NONE;
	if (s->step == STK_REST) {
		for (i = 0; i < 4; i++) {
			s->mid[i] = s->lo[i] = s->hi[i] = raw[i];
			s->live[i].mid = raw[i];
			s->live[i].idx = i;
		}
		s->step = STK_LUP;
	} else if (stk_is_push(s->step)) {
		int far, best = stk_furthest(s, raw, &far);
		int dir = s->step == STK_LUP ? 1 : s->step == STK_LRIGHT ? 0 : s->step == STK_RUP ? 3 : 2;

		if (!stk_ready(s, raw)) {
			s->say = far <= STK_PUSHED ? STK_SAY_FURTHER : STK_SAY_SAME;
			return false;
		}
		s->push[dir] = raw[best];
		s->live[dir].idx = best;
		s->live[dir].mid = s->mid[best];
		/* for now, the ends as far as it was pushed; Edges finds them */
		if (dir == 1 || dir == 3) { s->live[dir].neg = raw[best]; s->live[dir].pos = 2 * s->mid[best] - raw[best]; }
		else { s->live[dir].pos = raw[best]; s->live[dir].neg = 2 * s->mid[best] - raw[best]; }
		s->step++;
		if (s->step == STK_EDGES) for (i = 0; i < 4; i++) s->lo[i] = s->hi[i] = raw[i];
	} else if (s->step == STK_EDGES) {
		for (i = 0; i < 4; i++) {
			int r0 = s->live[i].idx, m = s->mid[r0];
			/* the end on the side it was pushed, and the other */
			bool push_low = s->push[i] < m;
			int toward = push_low ? s->lo[r0] : s->hi[r0], away = push_low ? s->hi[r0] : s->lo[r0];

			if (abs(toward - m) < STK_PUSHED || abs(away - m) < STK_PUSHED) { s->say = STK_SAY_EDGES; return false; }
			if (i == 1 || i == 3) { s->live[i].neg = toward; s->live[i].pos = away; }
			else { s->live[i].pos = toward; s->live[i].neg = away; }
			s->live[i].mid = m;
		}
		return true;
	}
	return false;
}

#endif
