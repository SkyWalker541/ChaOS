/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: the Brick Pro's sticks for ports, as PortMaster expects them.
 *
 * Ports read the pad through SDL's game controller, laid out by run.sh's
 * CHAOS_PAD. That had buttons only, so a port on a Brick Pro saw no sticks at
 * all. Two things make the sticks usable there:
 *
 * - The mapping: which of SDL's axes is leftx, lefty, rightx and righty, and
 *   which way each runs. Calibrate Sticks (sticks.cfg) says which raw axis is
 *   which and which end is which; SDL numbers a device's axes in the order of
 *   their ABS codes, hats left out, so the number is worked out from the
 *   device's own axes, and a reversed axis gets SDL's "~".
 * - The range: brick-pad reports each axis as 0 to 4095, and SDL scales from
 *   the kernel's minimum and maximum with the middle between them. A Brick
 *   Pro's stick rests off that middle and travels about 850 each way, so as
 *   reported a port would see a stick that drifts and never reaches its end.
 *   For the port, each axis's range is set around its calibrated middle, as
 *   far each way as its shorter side, with a small flat zone at rest; the
 *   values themselves are untouched, and the range is put back after.
 *
 * No SDL or kernel headers here, so tools/portsticks-check.c can test it. */
#ifndef CHAOS_PORTSTICKS_H
#define CHAOS_PORTSTICKS_H

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { int idx, neg, mid, pos; } portsticks_cal;   /* plat_stick_cal */
typedef struct { int min, max, flat; } portsticks_range;

/* An axis that travels less than this from rest is not taken as a stick */
#define PORTSTICKS_MIN_SPAN 100

/* Before Calibrate Sticks has been run: each raw axis is its own, at rest
 * where it reads now, and - as a Brick Pro wires them - its value FALLS
 * toward the right and toward down, PORTSTICKS_DEFAULT_REACH each way. What
 * broke: the defaults had it rising, so every direction was the wrong way
 * round until the sticks were calibrated (the maintainer's Brick Pro,
 * 2026-12-09; its calibration: left X 2834 at the left, 2005 at rest, 1272 at
 * the right, and the other three the same way). The shortest way any
 * of its four went from rest was 696 (left Y, down); 650, a little under it,
 * leaves room for another Pro's stick going less far, so a stick pushed to
 * its end reaches the end; past it is held there. Diatom's port/brick.c has the
 * same two for games; keep them in step. */
#define PORTSTICKS_DEFAULT_REACH 650

static inline void portsticks_default(portsticks_cal *c, int axis, int rest)
{
	c->idx = axis;
	c->mid = rest;
	c->neg = rest + PORTSTICKS_DEFAULT_REACH;   /* the left or up end */
	c->pos = rest - PORTSTICKS_DEFAULT_REACH;   /* the right or down end */
}

/* HOW A STICK FEELS, each its own (the maintainer, 2026-12-31: as thorough as
 * MCON's app, and shown as it is). Three numbers, lines of sticks.cfg, only
 * those that aren't the usual:
 *
 *     dl 8     the left's dead zone: that much of a hundred from rest is nothing
 *     fl 100   its full push: from there on it is all the way
 *     cl 0     its response between the two: 1 to 10 Precise, finer near the
 *              middle, -1 to -10 Quick, more of it sooner; 0 straight
 *
 * and dr, fr and cr the right's. Every ChaOS before passes over them, as they
 * aren't five fields long. The same in chaos src/portsticks.h and chaos-diatom
 * port/port_sticks.h: keep them in step. */
typedef struct { int dead, full, curve; } stick_feel;
/* What a stick starts with, for the Hall effect sticks a Brick Pro has (the
 * maintainer, 2026-12-31). They don't wear, so they need none of the quarter
 * XInput allows a worn stick; but a spring doesn't bring one back to the same
 * place each time, so not nothing: 8%, some 60 of the 700 to 830 steps one
 * travels. All the way at 97%: no way round a stick reaches quite as far as the
 * next, and guides say 2 to 5% off the edge; the least of it that does, as
 * these are low sticks with a short way to go. And a little Precise, for the
 * same reason: on a short stick a small push is hard to hold. */
#define STICK_FEEL_USUAL { 8, 97, 2 }
#define STICK_DEAD_MAX  50
#define STICK_FULL_MIN  60
#define STICK_CURVE_MAX 10

/* True for one of those lines. A number out of its range is the usual one. */
static inline int stick_feel_line(const char *line, stick_feel feel[2])
{
	const stick_feel usual = STICK_FEEL_USUAL;
	char what, side, end;
	int v, r;

	if (sscanf(line, "%c%c %d%c", &what, &side, &v, &end) < 3 || (side != 'l' && side != 'r')) return 0;
	r = side == 'r';
	if (what == 'd')      feel[r].dead  = v >= 0 && v <= STICK_DEAD_MAX ? v : usual.dead;
	else if (what == 'f') feel[r].full  = v >= STICK_FULL_MIN && v <= 100 ? v : usual.full;
	else if (what == 'c') feel[r].curve = v >= -STICK_CURVE_MAX && v <= STICK_CURVE_MAX ? v : usual.curve;
	else return 0;
	return 1;
}

/* How far of the way a push `far` of the way (0 to 1) is, by its feel */
static inline double stick_answer(const stick_feel *f, double far)
{
	double d = f->dead / 100.0, e = f->full / 100.0, m;

	if (far <= d || far <= 0) return 0;
	m = (far - d) / (e - d);
	if (m >= 1) return 1;
	return f->curve ? pow(m, pow(2.0, f->curve / 10.0)) : m;
}

/* A stick at x, y, -1 to 1 each. The dead zone is round, by how far the stick
 * is from rest whichever way, and what is past it starts from nothing. It was
 * taken from each direction by itself until 2.9.7-test: a push nearly straight
 * lost its small half, so a walk or an aim caught on the four directions. */
static inline void stick_shape(const stick_feel *f, double x, double y, double out[2])
{
	double far = sqrt(x * x + y * y), k = far > 0 ? stick_answer(f, far) / far : 0;

	/* a corner of a square gate is past the round: both as far as they are */
	if (far > 1) k = 1;
	out[0] = x * k;
	out[1] = y * k;
}

/* In the menus, how far the left stick is pushed to press a direction, and how
 * near it comes back to let go: past half and under a third, further out with
 * a dead zone that would reach them */
static inline float portsticks_push(const stick_feel *f) { return f->dead + 15 > 50 ? (float)(f->dead + 15) / 100.0f : 0.5f; }
static inline float portsticks_back(const stick_feel *f) { return f->dead > 33 ? (float)f->dead / 100.0f : 0.33f; }

/* Whether either stick has a dead zone of the player's own: then a port's SDL
 * is told to keep to the ranges' flat part (SDL_LINUX_JOYSTICK_DEADZONES),
 * which it doesn't by itself, and the ranges are made for that */
static inline int portsticks_own_dead(const stick_feel feel[2])
{
	const stick_feel usual = STICK_FEEL_USUAL;

	return feel[0].dead != usual.dead || feel[1].dead != usual.dead;
}

/* For the four sticks' calibrations (lx, ly, rx, ry, as sticks.cfg), with
 * sdl_axis[r] SDL's number for raw axis r (-1 when SDL won't have it): the
 * mapping's fields into `out` ("leftx:a0,lefty:a1~," and so on, each ending
 * in a comma, empty when none), and each raw axis's range into `range`
 * (set[r] true for those to change). The number of sticks' axes mapped. */
static inline int portsticks_build(const portsticks_cal cal[4], const int sdl_axis[4],
                                   const stick_feel feel[2], char *out, size_t n,
                                   portsticks_range range[4], int set[4])
{
	static const char *const field[4] = { "leftx", "lefty", "rightx", "righty" };
	size_t used = 0;
	int i, mapped = 0;

	if (n) out[0] = '\0';
	for (i = 0; i < 4; i++) set[i] = 0;
	for (i = 0; i < 4; i++) {
		const portsticks_cal *c = &cal[i];
		int r = c->idx, up, down, span, w;

		if (r < 0 || r > 3 || sdl_axis[r] < 0 || set[r]) continue;
		up = abs(c->pos - c->mid);
		down = abs(c->neg - c->mid);
		span = up < down ? up : down;
		if (span < PORTSTICKS_MIN_SPAN) continue;
		w = snprintf(out + used, n - used, "%s:a%d%s,", field[i], sdl_axis[r],
		             c->pos < c->mid ? "~" : "");
		if (w < 0 || (size_t)w >= n - used) { out[used] = '\0'; break; }
		used += (size_t)w;
		/* its full push and its dead zone; SDL has no response of its own */
		{
			int all = span * feel[i / 2].full / 100, flat = span * feel[i / 2].dead / 100;

			/* SDL takes the flat part off both ends as well as the middle and
			 * divides by what is left of the range, four flats less (its
			 * ConfigJoystick and AxisCorrect): at a dead zone of half the full
			 * push that is nothing, and past it the stick ran backwards (the
			 * separate review, 2026-12-31). So the range is a flat wider each
			 * way, which puts all the way where it was asked for, and the two
			 * are never nearer than a fifth, where its 32 bits still hold. */
			if (portsticks_own_dead(feel)) {
				if (flat > all - span / 5) flat = all - span / 5;
				all += flat;
			}
			range[r].min = c->mid - all;
			range[r].max = c->mid + all;
			range[r].flat = flat;
		}
		set[r] = 1;
		mapped++;
	}
	return mapped;
}

#endif
