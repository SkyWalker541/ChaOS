/* ChaOS: Appearance > CRT Filter (src/crtfilter.c): every look, at every mix of its
 * steps: as light as no filter, whole pixels, no color of its own, dark only at the
 * corners, and words as small as a menu's still read through it. */
#include "../src/crtfilter.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define W 1024
#define H 768
static uint32_t px[W * H];
static int bad;
static double lines_of[CRT_LOOKS][CRT_LINE_SIZES][CRT_STEPS][CRT_STEPS];
static void ck(bool ok, const char *what) { printf("  %s  %s\n", ok ? "ok  " : "FAIL", what); if (!ok) bad++; }

/* The light of one color over a part of the screen, through the filter: of white 1 */
static double through(int x0, int y0, int w, int h, const int rgb[3], int only)
{
	static const double Y[3] = { .2126, .7152, .0722 };
	double s = 0;

	for (int y = y0; y < y0 + h; y++) for (int x = x0; x < x0 + w; x++) for (int c = 0; c < 3; c++) {
		double v = rgb[c] * (double)(px[y * W + x] >> (16 - 8 * c) & 255) / (double)CRT_ONE;

		if (only < 0 || only == c) s += pow((v > 255 ? 255 : v) / 255, 2.2) * (only < 0 ? Y[c] : 1);
	}
	return s / (w * h);
}

/* How much the picture goes lighter and darker every `of` pixels, across or down:
 * 0 flat, 1 all the way */
static double swing(int of, bool down, int line)
{
	static const int ON[3] = { 90, 90, 90 };
	double re = 0, im = 0, all = 0;

	for (int i = 0; i < 24; i++) {
		const double v = down ? through(0, i, 24, 1, ON, -1) : through(i, 0, 1, line, ON, -1);      /* along one line: the next is set off */

		re += v * cos(2 * M_PI * i / of); im += v * sin(2 * M_PI * i / of); all += v;
	}
	return 2 * sqrt(re * re + im * im) / all;
}

/* The least swing an eye sees at that size, `ppi` pixels to the inch, held 35 cm
 * away (Mannos and Sakrison's curve, its best taken as 1 part in 100) */
static double least(int of, double ppi)
{
	const double f = 2 * 350 * tan(M_PI / 360) / (of * 25.4 / ppi) * .114;

	return .01 / (2.6 * (.0192 + f) * exp(-pow(f, 1.1)) / .98);
}

int main(void)
{
	/* a menu's quiet words on its panel, and the white ones */
	static const int WORDS[3] = { 150, 154, 172 }, PANEL[3] = { 20, 23, 34 }, WHITE[3] = { 240, 240, 245 }, GRAY[3] = { 90, 90, 90 };
	bool even = true, gray = true, whole = true, corners = true, apart = true;
	double seen_lines = 99, seen_mask = 99, apart_l = 99, apart_m = 99, stroke = 99;
	double worst = 99, far = 99, light = 9, flat = pow(90 / 255.0, 2.2), row[24];
	int look, l, z, m, c, b, i, j, k;
	uint32_t was = 0;

	for (look = 1; look < CRT_LOOKS; look++) for (l = 0; l < CRT_STEPS; l++) for (z = 0; z < CRT_LINE_SIZES; z++) for (m = 0; m < CRT_STEPS; m++) {
		const crt_set s = { l, z, m };
		double rgb[3], dark;

		for (b = 0; b < CRT_BRIGHTS; b++) {
			crt_make(px, W, H, W * 4, look, &s, 0, b);
			for (i = 0; i < 3; i++) {
				rgb[i] = through(0, 0, 24, 24, GRAY, i) / flat;
				if (fabs(rgb[i] - CRT_BRIGHT[b].v / 100.0) > .03) even = false;
			}
			if (fabs(rgb[0] - rgb[1]) > .02 || fabs(rgb[1] - rgb[2]) > .02) gray = false;
			dark = through(0, 0, 24, 24, PANEL, -1);
			for (j = 0; j < 24; j++) {      /* the darkest line across the words */
				row[j] = (through(0, j, 24, 1, WORDS, -1) + .05) / (dark + .05);
				if (row[j] < worst) worst = row[j];
			}
			/* and a letter's upright, three pixels wide, wherever it falls */
			for (j = 0; j < 12; j++) {
				const double up = (through(j, 0, 3, 24, WORDS, -1) + .05) / (dark + .05);

				if (up < stroke) stroke = up;
			}
			if (b == CRT_BRIGHT_USUAL && through(0, 0, 24, 24, WHITE, -1) / (pow(240 / 255.0, 2.2)) < light)
				light = through(0, 0, 24, 24, WHITE, -1) / pow(240 / 255.0, 2.2);
		}
		crt_make(px, W, H, W * 4, look, &s, 0, CRT_BRIGHT_USUAL);
		{      /* on the Brick, 400 to the inch; the Pro's 324 are larger, and easier */
			static double was_m;
			const int px_line = CRT_LINE_SIZE[z].v, px_set = 3 * CRT_LOOK[look].dot;
			const double sl = swing(px_line, true, 0) / least(px_line, 400), sm = CRT_LOOK[look].mask ? swing(px_set, false, px_line) / least(px_set, 400) : 99;

			if (sl < seen_lines) seen_lines = sl;
			if (sm < seen_mask) seen_mask = sm;
			if (m && CRT_LOOK[look].mask && sm / was_m < apart_m) apart_m = sm / was_m;
			was_m = sm;
			lines_of[look][z][m][l] = sl;
			if (l && sl / lines_of[look][z][m][l - 1] < apart_l) apart_l = sl / lines_of[look][z][m][l - 1];
		}
		for (i = 0; i < W * H; i++) if (px[i] >> 24 != 255) whole = false;
		for (j = 0; j < H - 24; j += 7) for (i = 0; i < W - 12; i += 5)
			if (px[j * W + i] != px[(j + 24) * W + i] || px[j * W + i] != px[j * W + i + 12]) whole = false;
		for (c = 0, dark = 9; c < CRT_CORNERS; c++) {
			double mid, edge, words;

			crt_make(px, W, H, W * 4, look, &s, c, 0);      /* Soft, the darkest */
			/* the last word of a full menu's last line, and a whole menu's first */
			words = (through(912, 648, 24, 24, WORDS, -1) + .05) / (through(912, 648, 24, 24, PANEL, -1) + .05);
			if (words < far) far = words;
			mid = through(504, 384, 24, 24, GRAY, 1) / flat;
			edge = through(0, 0, 24, 24, GRAY, 1) / flat;
			if (fabs(mid - CRT_BRIGHT[0].v / 100.0) > .03 || edge >= dark || edge < .05) corners = false;
			dark = edge;
		}
	}
	printf("its picture, at every mix of steps:\n");
	ck(even, "a gray is as light as Brightness says, and at Normal as without it");
	ck(gray, "with no color of its own");
	ck(whole, "whole pixels, the same all over");
	ck(corners, "Dark Corners: darker with each step, never black, the middle left alone");
	printf("       words at their worst line %.1f to 1, by a corner %.1f to 1; white keeps %.0f%%\n", worst, far, light * 100);
	ck(worst >= 3, "a menu's quiet words read on every line, 3 to 1 or better");
	ck(far >= 3, "and by the darkest corner");
	ck(stroke >= 4, "a letter's upright reads wherever the stripes fall on it");
	printf("       on a Brick held 35 cm away: lines %.1f times the least an eye sees, color %.1f; a step up %.0f%% and %.0f%% stronger\n",
	       seen_lines, seen_mask, apart_l * 100 - 100, apart_m * 100 - 100);
	ck(seen_lines >= 2.5 && seen_mask >= 2.5, "Light can be seen on a Brick's screen, in every look and size");
	ck(apart_l >= 1.2 && apart_m >= 1.2, "and each step from the one before it");
	ck(light >= .8, "white stays white: four fifths of its light or more");
	for (look = 1; look < CRT_LOOKS; look++) {
		uint32_t h = 2166136261u;

		crt_make(px, W, H, W * 4, look, &CRT_LOOK[look].usual, 0, CRT_BRIGHT_USUAL);
		for (k = 0; k < W * 24; k++) h = (h ^ px[k]) * 16777619u;
		if (h == was) apart = false;
		was = h;
	}
	ck(apart, "each look is a look of its own");
	{
		static uint32_t from[259], to[260];
		bool near = true;
		int n;

		for (n = 0; n <= 259; n += n < 9 ? 1 : 50) {      /* every length, for what does four at once */
			for (i = 0; i < n; i++) from[i] = (uint32_t)(i * 7919 + n) * 2654435761u;
			to[n] = 0x12345678;
			crt_through(to, from, px + 40, n);
			if (to[n] != 0x12345678) near = false;
			for (i = 0; i < n; i++) for (c = 0; c < 24; c += 8) {
				const int g = (int)((from[i] >> c & 255) * (px[40 + i] >> c & 255) * 2 / 255), want = g > 255 ? 255 : g;

				if (abs((int)(to[i] >> c & 255) - want) > 2 || to[i] >> 24 != 255) near = false;
			}
		}
		ck(near, "what the CPU shows goes through it as what the GPU does");
	}
	ck(crt_look_of("grille") == CRT_GRILLE && crt_look_of("no such") == CRT_OFF, "a look the card names, and one it doesn't have");
	printf(bad ? "%d FAILED\n" : "all ok\n", bad);
	return bad != 0;
}
