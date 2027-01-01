/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Calibrate Sticks (src/stickcal.h). What broke: a stick held for 0.6 s moved
 * on by itself, and the next step took the same stick, still pushed the old
 * way, for its own. A step moves only on a press now, and never on an axis
 * that is already taken. */
#include "stickcal.h"

#include <stdio.h>
#include <string.h>

static int bad;
#define CHECK(c, m) do { if (!(c)) { printf("FAIL: %s (line %d)\n", m, __LINE__); bad = 1; } } while (0)

/* A Brick Pro's sticks: rest about 2000, 850 either way, up is a high reading
 * or a low one, and the axes in either order */
static void walk(int up_axis, int sign)
{
	int rest[4] = { 2005, 1990, 2040, 1980 }, raw[4], i, k, s;
	stk_state st;

	memset(&st, 0, sizeof st);
	memcpy(raw, rest, sizeof raw);
	CHECK(!stk_press(&st, raw) && st.step == STK_LUP, "the middles are taken on a press");
	for (s = 0; s < 2; s++) {
		int up = s * 2 + up_axis, right = s * 2 + !up_axis, at = STK_LUP + s * 2;

		/* pressed with the stick at rest, or hardly pushed: stays, and says so */
		CHECK(!stk_press(&st, raw) && st.step == at && st.say == STK_SAY_FURTHER, "a press at rest moved on");
		raw[up] = rest[up] + sign * 200;
		CHECK(!stk_press(&st, raw) && st.step == at, "a small push was taken");
		/* pushed and held for ten seconds of passes: nothing moves by itself */
		raw[up] = rest[up] + sign * 850;
		for (k = 0; k < 1250; k++) { stk_track(&st, raw); CHECK(st.step == at, "it moved on with no button"); }
		CHECK(stk_ready(&st, raw), "a full push isn't taken as ready");
		stk_press(&st, raw);
		CHECK(st.step == at + 1 && st.live[s * 2 + 1].idx == up, "up wasn't taken");
		/* still held up: a second press isn't right */
		CHECK(!stk_ready(&st, raw), "up, still held, reads as right");
		CHECK(!stk_press(&st, raw) && st.step == at + 1 && st.say == STK_SAY_SAME, "up, still held, was taken as right");
		raw[up] = rest[up];
		raw[right] = rest[right] + sign * 850;
		stk_press(&st, raw);
		CHECK(st.step == at + 2 && st.live[s * 2].idx == right, "right wasn't taken");
		memcpy(raw, rest, sizeof raw);
	}
	CHECK(st.step == STK_EDGES, "not at the edges");
	CHECK(!stk_press(&st, raw) && st.say == STK_SAY_EDGES && st.step == STK_EDGES, "saved with the edges never reached");
	for (i = 0; i < 4; i++) {
		raw[i] = rest[i] - 870; stk_track(&st, raw);
		raw[i] = rest[i] + 860; stk_track(&st, raw);
		raw[i] = rest[i];
	}
	CHECK(stk_press(&st, raw), "the edges weren't enough");
	for (s = 0; s < 2; s++) {
		stk_axis x = st.live[s * 2], y = st.live[s * 2 + 1];
		int up = s * 2 + up_axis, right = s * 2 + !up_axis;

		CHECK(y.idx == up && y.mid == rest[up] && y.neg == rest[up] + (sign > 0 ? 860 : -870) &&
		      y.pos == rest[up] + (sign > 0 ? -870 : 860), "up and down are wrong");
		CHECK(x.idx == right && x.mid == rest[right] && x.pos == rest[right] + (sign > 0 ? 860 : -870) &&
		      x.neg == rest[right] + (sign > 0 ? -870 : 860), "left and right are wrong");
	}
}

int main(void)
{
	stk_state st;
	int up, raw[4] = { 2000, 2000, 2000, 2000 };

	for (up = 0; up < 2; up++) { walk(up, 1); walk(up, -1); }
	/* back: a step at a time, and out from the first */
	memset(&st, 0, sizeof st);
	CHECK(!stk_back(&st), "back from the first step stays");
	stk_press(&st, raw);
	raw[1] = 1100;
	stk_press(&st, raw);
	CHECK(st.step == STK_LRIGHT && stk_back(&st) && st.step == STK_LUP && stk_back(&st) && st.step == STK_REST && !stk_back(&st),
	      "back doesn't go a step at a time");
	st.step = STK_DONE;
	CHECK(!stk_back(&st), "back from Done stays");
	if (!bad) printf("ok: Calibrate Sticks moves on a button, never by itself\n");
	return bad;
}
