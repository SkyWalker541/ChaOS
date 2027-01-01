/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Hardware Test's list and summary (src/hwtest.h): the stick clicks counted
 * only on a device with sticks, and the log naming every button never seen,
 * so a new device's report says what didn't reach ChaOS. */
#include "hwtest.h"
#include "scrtest.h"

static int fails;
#define CHECK(c, m) do { if (!(c)) { fprintf(stderr, "hwtest-check: %s\n", m); fails++; } } while (0)

int main(void)
{
	bool seen[HWT_COUNT] = { false };
	char miss[256];
	int b;

	CHECK(hwtest_total(false) == HWT_COUNT - 3 && hwtest_total(true) == HWT_COUNT, "the totals");
	for (b = 0; b < HWT_COUNT; b++) seen[b] = true;
	seen[HWT_L3] = seen[HWT_R3] = seen[HWT_HOME] = false;
	CHECK(hwtest_summary(seen, false, miss, sizeof miss) == HWT_COUNT - 3 && !miss[0],
	      "a Brick with every button seen still asked for L3, R3 and Home");
	CHECK(hwtest_summary(seen, true, miss, sizeof miss) == HWT_COUNT - 3 && !strcmp(miss, "L3, R3, Home"),
	      "a Brick Pro's missing stick clicks and Home weren't named");
	seen[HWT_F2] = false;
	hwtest_summary(seen, true, miss, sizeof miss);
	CHECK(!strcmp(miss, "L3, R3, F2, Home"), "a missing F2 wasn't named in order");
	for (b = 0; b < HWT_COUNT; b++) seen[b] = false;
	hwtest_summary(seen, true, miss, 16);
	CHECK(strlen(miss) < 16, "the list ran past its room");
	for (b = 0; b < HWT_COUNT; b++) CHECK(HWT_NAME[b] && HWT_NAME[b][0], "a button with no name");
	for (b = 0; b < ST_TESTS; b++) {      /* Screen Test: every step has its name, and no more steps than names */
		int k;

		CHECK(ST_TEST[b].name && ST_TEST[b].hint && ST_TEST[b].look && ST_TEST[b].steps >= 1 && ST_TEST[b].steps <= 6, "a test with something missing");
		for (k = 0; k < ST_TEST[b].steps; k++) CHECK(ST_TEST[b].step[k], "a step with no name");
	}
	CHECK(ST_TEST[ST_GAMES].steps == (int)(sizeof ST_GAME / sizeof *ST_GAME), "a picture of each console's pixels");
	for (b = 0; b < 4; b++)
		CHECK(ST_GAME[b].w * ST_GAME[b].times <= 1024 && ST_GAME[b].h * ST_GAME[b].times <= 768 &&
		      (ST_GAME[b].w * (ST_GAME[b].times + 1) > 1024 || ST_GAME[b].h * (ST_GAME[b].times + 1) > 768), "a console's size isn't its largest whole one");
	CHECK(!st_late(16.7, 60) && !st_late(24, 60) && st_late(33.4, 60) && !st_late(33.4, 0), "what counts as a late picture");
	if (fails) return 1;
	printf("ok: Hardware Test names what never reached ChaOS\n");
	return 0;
}
