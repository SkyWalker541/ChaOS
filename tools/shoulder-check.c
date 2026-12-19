/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: L1 and R1 on Muse's and Lore's screens (src/shoulder.h), walked
 * through every case, a pass every 16 ms as the screens poll.
 *
 * What broke: a held shoulder repeated the skip after 300 ms every 90 ms,
 * about eleven tracks or chapters a second, so a shoulder pressed in a pocket
 * lost a book's place (the iPod audit, 2026-12-18). The "held two seconds"
 * case counts skips and fails on that rule (OLD_RULE=1 builds it). */
#include <stdio.h>
#include <string.h>

#include "../src/shoulder.h"

static int bad;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); bad = 1; } } while (0)

typedef struct { int taps, seeks, first_seek_at; } tally;

/* Pressed at `t0`, held for `hold` ms (0: pressed and let go in one pass),
 * then nothing for `after` ms. `fresh`: the press is seen starting (pressed);
 * otherwise it was down already when the screen started, down_since 0. */
static tally run(shoulder_state *st, unsigned t0, unsigned hold, unsigned after, int fresh)
{
	tally n = { 0, 0, -1 };
	unsigned t, since = fresh ? t0 : 0;
	int first = 1;

	for (t = t0; t <= t0 + hold + after; t += 16) {
		int down = hold ? t < t0 + hold : 0;
		int pressed = fresh && first;
		shoulder_act a;

#ifdef OLD_RULE
		/* the rule until 2.9.2-test: in_repeat, 300 ms then every 90 */
		static unsigned last;
		(void)st;
		a = SHO_NONE;
		if (pressed) { a = SHO_TAP; last = 0; }
		else if (down && t - since >= 300 && t - last >= 90) { a = SHO_TAP; last = t; }
#else
		a = shoulder_step(st, pressed, down, since, t);
#endif
		first = 0;
		if (a == SHO_TAP) n.taps++;
		if (a == SHO_SEEK) { if (n.first_seek_at < 0) n.first_seek_at = (int)(t - t0); n.seeks++; }
	}
	return n;
}

int main(void)
{
	shoulder_state st;
	tally n;

	memset(&st, 0, sizeof st);
	n = run(&st, 1000, 100, 200, 1);
	CHECK(n.taps == 1 && n.seeks == 0, "a 100 ms tap: %d skips, %d seeks (want 1, 0)", n.taps, n.seeks);

	memset(&st, 0, sizeof st);
	n = run(&st, 1000, 0, 100, 1);
	CHECK(n.taps == 1 && n.seeks == 0, "pressed and let go in one pass: %d skips, %d seeks (want 1, 0)",
	      n.taps, n.seeks);

	memset(&st, 0, sizeof st);
	n = run(&st, 1000, 2000, 200, 1);
	CHECK(n.taps == 0, "held two seconds: %d skips (want 0; it raced through the album)", n.taps);
	CHECK(n.seeks >= 15 && n.seeks <= 18, "held two seconds: %d seek steps (want about 16, one every 90 ms from 500)",
	      n.seeks);
	CHECK(n.first_seek_at >= 500 && n.first_seek_at < 520, "the first seek at %d ms (want 500)", n.first_seek_at);

	memset(&st, 0, sizeof st);
	n = run(&st, 1000, 480, 200, 1);
	CHECK(n.taps == 1 && n.seeks == 0, "let go at 480 ms: %d skips, %d seeks (want 1, 0)", n.taps, n.seeks);

	/* one press after another: the state is clean for the next */
	memset(&st, 0, sizeof st);
	n = run(&st, 1000, 1000, 100, 1);
	n = run(&st, 3000, 100, 100, 1);
	CHECK(n.taps == 1 && n.seeks == 0, "a tap after a hold: %d skips, %d seeks (want 1, 0)", n.taps, n.seeks);

	/* down already when the screen began (its input cleared): nothing,
	 * held or let go */
	memset(&st, 0, sizeof st);
	n = run(&st, 1000, 1500, 200, 0);
	CHECK(n.taps == 0 && n.seeks == 0, "a press from the screen before: %d skips, %d seeks (want 0, 0)",
	      n.taps, n.seeks);

	/* a screen change mid-hold: the state says a press, the input says none
	 * (cleared, then the same finger still down) */
	memset(&st, 0, sizeof st);
	(void)shoulder_step(&st, 1, 1, 1000, 1000);
	CHECK(shoulder_step(&st, 0, 0, 0, 1100) == SHO_NONE, "a release after the input was cleared is a skip");
	CHECK(shoulder_step(&st, 0, 0, 0, 1116) == SHO_NONE, "nothing after that");

	/* the clock wrapping (49 days on): still a tap, still a hold */
	memset(&st, 0, sizeof st);
	n = run(&st, 0xFFFFFF00u, 100, 100, 1);
	CHECK(n.taps == 1 && n.seeks == 0, "a tap over the clock's wrap: %d skips, %d seeks", n.taps, n.seeks);

	if (bad) { printf("shoulder: FAILED\n"); return 1; }
	printf("ok: L1/R1 tap skips, hold seeks, never both\n");
	return 0;
}
