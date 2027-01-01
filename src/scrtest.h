/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: Screen Test (MENU > System Settings > Screen Test), for the Brick's
 * screen, the Brick Hammer's the same, and the Brick Pro's (the maintainer,
 * 2027-01-01). What there is to look at, and what to look for, in words a
 * player can use; the drawing is in main.c (st_*). No SDL here, for
 * tools/hwtest-check.c. */
#ifndef CHAOS_SCRTEST_H
#define CHAOS_SCRTEST_H

enum { ST_DEAD, ST_LEAK, ST_EVEN, ST_SHADES, ST_SMOOTH, ST_SHARP, ST_EDGES, ST_MOTION, ST_GAMES, ST_STUCK, ST_TESTS };

typedef struct {
	const char *name, *hint;      /* its row */
	int steps;
	const char *step[6];          /* each one's name */
	const char *look;             /* what to look for */
} st_test;

static const st_test ST_TEST[ST_TESTS] = {
	[ST_DEAD]   = { "Dead Pixels",  "A dot that stays dark, or stays lit", 5, { "Black", "White", "Red", "Green", "Blue" },
	                "Look for a dot of the wrong color" },
	[ST_LEAK]   = { "Light Leaks",  "Best in a dark room", 1, { "Black, brightness all the way up" },
	                "Light at an edge or corner. A little is usual" },
	[ST_EVEN]   = { "Even Light",   "One gray all over, or patches", 4, { "Dark gray", "Gray", "Light gray", "White" },
	                "Look for patches, tints and dark corners" },
	[ST_SHADES] = { "Shades",       "The darkest and the lightest ones", 2, { "Darkest", "Lightest" },
	                "Each square should only just show" },
	[ST_SMOOTH] = { "Smooth Color", "From black to each color", 2, { "Grays", "Colors" },
	                "Smooth from end to end, no clear stripes" },
	[ST_SHARP]  = { "Sharpness",    "Lines one pixel wide", 3, { "Squares", "Lines down", "Lines across" },
	                "An even gray, with no ripples" },
	[ST_EDGES]  = { "Edges",        "The whole picture is on the screen", 1, { "The outermost pixels" },
	                "The white line goes all the way round" },
	[ST_MOTION] = { "Motion",       "Tearing, jumps and ghosts", 2, { "Bars", "Ghosts" },
	                "It should glide, with no tears or jumps" },
	[ST_GAMES]  = { "Game Pixels",  "Each console's, at its Integer size", 4,
	                { "Game Boy, 5 times", "Game Boy Advance, 4 times", "NES and SNES, 3 times", "PlayStation, 3 times" },
	                "Every square should be the same size" },
	[ST_STUCK]  = { "Wake a Stuck Pixel", "A small square that flashes fast", 1, { "" },
	                "Put the square over it for ten minutes" },
};

/* Each console's picture at its size on the 1024x768 both screens have */
static const struct { int w, h, times; } ST_GAME[4] = { { 160, 144, 5 }, { 240, 160, 4 }, { 256, 224, 3 }, { 320, 240, 3 } };

/* A frame this much later than the screen's own was missed */
static inline int st_late(double ms, double hz) { return hz > 1 && ms > 1500.0 / hz; }

#endif
