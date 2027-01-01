/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Brick Pro's sticks for ports (src/portsticks.h).
 *
 * What broke: run.sh's pad for ports had buttons only, so a port on a Brick
 * Pro saw no sticks, and the axes as brick-pad reports them (0-4095, the
 * stick resting off the middle, ~850 each way) would have read as a drifting
 * stick that never reaches its end. This checks the mapping follows
 * Calibrate Sticks (which raw axis, which way), SDL's numbering, and that
 * each range is centred on the stick's rest, as far as its shorter side. */
#include "portsticks.h"

static int fails;
#define CHECK(c, m) do { if (!(c)) { fprintf(stderr, "portsticks-check: %s\n", m); fails++; } } while (0)

/* SDL 2's, for an axis with its flat part kept to */
static int sdl_axis_value(const portsticks_range *r, int value)
{
	int c0 = (r->max + r->min) - 2 * r->flat, c1 = (r->max + r->min) + 2 * r->flat;
	int t = (r->max - r->min) - 4 * r->flat, c2 = t ? (1 << 28) / t : 0;

	value *= 2;
	if (value > c0) { if (value < c1) return 0; value -= c1; }
	else value -= c0;
	value = (int)((unsigned)value * (unsigned)c2);
	value >>= 13;
	return value < -32768 ? -32768 : value > 32767 ? 32767 : value;
}

static const stick_feel normal[2] = { { 8, 100, 0 }, { 8, 100, 0 } };

int main(void)
{
	/* lx on raw 0, ly on raw 1 reversed (up is the higher value), rx and ry
	 * swapped onto raws 3 and 2 */
	portsticks_cal cal[4] = {
		{ 0, 1200, 2050, 2900 },
		{ 1, 2950, 2100, 1300 },
		{ 3, 1100, 1950, 2700 },
		{ 2, 1150, 2000, 2850 },
	};
	int sdl[4] = { 0, 1, 3, 4 };   /* an ABS_Z between Y and RX makes RX a3 */
	portsticks_range rg[4];
	int set[4];
	char map[128];

	CHECK(portsticks_build(cal, sdl, normal, map, sizeof map, rg, set) == 4, "not every axis was mapped");
	CHECK(!strcmp(map, "leftx:a0,lefty:a1~,rightx:a4,righty:a3,"), map);
	CHECK(set[0] && set[1] && set[2] && set[3], "a range was left out");
	CHECK(rg[0].min == 2050 - 850 && rg[0].max == 2050 + 850, "lx not centred on its rest");
	/* ly: 850 one way, 800 the other - the shorter, so both ends reach 1 */
	CHECK(rg[1].min == 2100 - 800 && rg[1].max == 2100 + 800, "ly not its shorter side");
	CHECK(rg[3].min == 1950 - 750 && rg[3].max == 1950 + 750, "rx's range not on its own raw axis");
	CHECK(rg[0].flat > 0 && rg[0].flat < 850 / 4, "lx's flat zone not small");

	/* An axis SDL won't number, or one that barely moves, isn't a stick */
	{
		int sdl2[4] = { 0, -1, 2, 3 };
		portsticks_cal c2[4] = { cal[0], cal[1], { 3, 1940, 1950, 1960 }, cal[3] };

		CHECK(portsticks_build(c2, sdl2, normal, map, sizeof map, rg, set) == 2, "a missing or still axis was mapped");
		CHECK(!strcmp(map, "leftx:a0,righty:a2,"), map);
		CHECK(!set[1] && !set[3], "a range was set for an axis left out");
	}
	/* Two sticks on one raw axis (a bad sticks.cfg): the first only */
	{
		portsticks_cal c3[4] = { cal[0], { 0, 1200, 2050, 2900 }, cal[2], cal[3] };

		CHECK(portsticks_build(c3, sdl, normal, map, sizeof map, rg, set) == 3, "one raw axis was mapped twice");
	}
	/* Too little room: nothing half written */
	CHECK(portsticks_build(cal, sdl, normal, map, 12, rg, set) <= 1 && strlen(map) < 12, "the mapping overran");

	/* Uncalibrated, the defaults run each direction the way a Brick Pro's
	 * do. What broke: they had the raw value rising toward right and down,
	 * and every direction was backwards until Calibrate Sticks was run. The
	 * maintainer's Pro's calibration (2026-12-09) is the reference: the
	 * defaults must agree with it on which end is which, and reach no further
	 * than it does, so a stick pushed to its end reaches the end. */
	{
		static const portsticks_cal pro[4] = {
			{ 0, 2834, 2005, 1272 }, { 1, 2961, 2027, 1331 },
			{ 2, 3118, 2070, 1010 }, { 3, 3153, 2054, 1101 },
		};
		portsticks_cal d[4];
		int i, same = 1, reach = 1;

		for (i = 0; i < 4; i++) {
			portsticks_default(&d[i], i, pro[i].mid);
			if (d[i].idx != pro[i].idx || (d[i].pos < d[i].mid) != (pro[i].pos < pro[i].mid) ||
			    (d[i].neg > d[i].mid) != (pro[i].neg > pro[i].mid)) same = 0;
			if (abs(d[i].pos - d[i].mid) > abs(pro[i].pos - pro[i].mid) ||
			    abs(d[i].neg - d[i].mid) > abs(pro[i].neg - pro[i].mid)) reach = 0;
		}
		CHECK(same, "uncalibrated, a stick runs the other way from a Brick Pro's");
		CHECK(reach, "uncalibrated, a stick's end is past where a Brick Pro's goes");
		/* and for a port: every axis reversed, as the calibration has it */
		CHECK(portsticks_build(d, sdl, normal, map, sizeof map, rg, set) == 4, "uncalibrated, not every axis mapped");
		CHECK(!strcmp(map, "leftx:a0~,lefty:a1~,rightx:a3~,righty:a4~,"), map);
		CHECK(portsticks_build(pro, sdl, normal, map, sizeof map, rg, set) == 4 &&
		      !strcmp(map, "leftx:a0~,lefty:a1~,rightx:a3~,righty:a4~,"),
		      "the calibration's own mapping differs from the defaults'");
	}

	{	/* how it feels: the lines, the numbers out of range, and the shape */
		stick_feel f[2] = { STICK_FEEL_USUAL, STICK_FEEL_USUAL };
		double a[2], b[2], c[2];
		int i, last = -1;

		CHECK(stick_feel_line("dl 30\n", f) && f[0].dead == 30 && f[1].dead == 8, "dl isn't the left's alone");
		CHECK(stick_feel_line("fr 80", f) && f[1].full == 80 && f[0].full == 97, "fr isn't the right's alone");
		CHECK(stick_feel_line("cr -4\n", f) && f[1].curve == -4 && f[0].curve == 2, "cr isn't the right's alone");
		CHECK(!stick_feel_line("lx 0 2834 2005 1272\n", f) && !stick_feel_line("# dl 20\n", f) && !stick_feel_line("", f) &&
		      f[0].dead == 30, "another line was taken for how it feels");
		CHECK(stick_feel_line("dl 90", f) && f[0].dead == 8 && stick_feel_line("fl 5", f) && f[0].full == 97 &&
		      stick_feel_line("cl 99", f) && f[0].curve == 2, "a number out of range was kept");
		f[0] = (stick_feel){ 12, 100, 0 };
		for (i = 0; i < 360; i += 5) {
			double w = i * 3.14159265 / 180;

			stick_shape(&f[0], 0.119 * cos(w), 0.119 * sin(w), a);
			stick_shape(&f[0], 0.13 * cos(w), 0.13 * sin(w), b);
			CHECK(!a[0] && !a[1], "inside the round dead zone moved");
			CHECK(hypot(b[0], b[1]) > 0 && hypot(b[0], b[1]) < 0.02, "past its edge doesn't start from nothing");
		}
		stick_shape(&f[0], 0.9, 0.09, a);
		CHECK(a[1] > 0.06, "a nearly straight push lost its small half");
		f[1] = (stick_feel){ 0, 80, 0 };
		stick_shape(&f[1], 0.81, 0, a); CHECK(a[0] == 0.81 / 0.81, "a full push point isn't all the way");
		stick_shape(&f[1], 0.01, 0, a); CHECK(a[0] > 0, "with no dead zone, a little is nothing");
		for (i = 0; i <= 100; i++) {
			f[1] = (stick_feel){ 8, 97, 0 };  stick_shape(&f[1], i / 100.0, 0, a);
			f[1].curve = 5;                    stick_shape(&f[1], i / 100.0, 0, b);
			f[1].curve = -5;                   stick_shape(&f[1], i / 100.0, 0, c);
			CHECK(b[0] <= a[0] && a[0] <= c[0], "Precise isn't under, or Quick isn't over");
			CHECK((int)(c[0] * 1000) >= last, "further isn't more");
			last = (int)(c[0] * 1000);
		}
		CHECK(a[0] == 1 && b[0] == 1 && c[0] == 1, "the end isn't the end with a curve");
		stick_shape(&f[1], 1, 1, a); CHECK(a[0] == 1 && a[1] == 1, "a corner isn't both ends");
		stick_shape(&f[1], -0.5, 0.25, a); CHECK(a[0] < 0 && fabs(a[1] / a[0] + 0.5) < 1e-9, "a curve turned the push");
	}
	{	/* and a port's ranges by them */
		stick_feel f[2] = { { 30, 80, 3 }, { 0, 100, 0 } };
		int i, d, e;

		/* through SDL's own sum (SDL_sysjoystick.c, ConfigJoystick and
		 * AxisCorrect, in its 32 bits), at every dead zone and full push: nothing
		 * inside the one, all the way from the other, more for more between, and
		 * no stick running backwards even where it goes past */
		for (d = 0; d <= 50; d++) for (e = 60; e <= 100; e += 5) {
			int v, last = -1;

			f[0] = (stick_feel){ d, e, 0 }; f[1] = (stick_feel){ 13, 100, 0 };
			CHECK(portsticks_build(cal, sdl, f, map, sizeof map, rg, set) == 4, "an axis left out");
			for (v = 0; v <= 850 * 17 / 10; v += 5) {
				int out = sdl_axis_value(&rg[0], 2050 + v), share = v * 100 / 850;

				if (out < last || out < 0) { CHECK(0, "a port's stick runs backwards"); d = 99; break; }
				last = out;
				if (share < d - 1 && share < e - 21 && out) { CHECK(0, "a push inside the dead zone reaches a port"); d = 99; break; }
				if (share > e && out < 32000) { fprintf(stderr, "%d/%d at %d: %d\n", d, e, share, out); CHECK(0, "a full push isn't all the way in a port"); d = 99; break; }
				if (share < e - 3 && share > 0 && out >= 32767) { CHECK(0, "all the way before the full push"); d = 99; break; }
			}
		}
		for (i = 0; i <= 50; i++) {
			f[0].dead = i;
			CHECK(portsticks_push(&f[0]) > portsticks_back(&f[0]) + 0.1f && portsticks_push(&f[0]) < 0.7f, "a menu's push and letting go too near");
		}
		CHECK(portsticks_push(&normal[0]) == 0.5f && portsticks_back(&normal[0]) == 0.33f, "the usual isn't what the menus had");
	}

	if (fails) return 1;
	printf("ok: the Brick Pro's sticks reach ports, calibrated\n");
	return 0;
}
