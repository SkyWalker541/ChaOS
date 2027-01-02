/* ChaOS: Appearance > CRT Filter (src/crtfilter.c): every look, at every mix of its
 * steps: as light as no filter, whole pixels, no color of its own, dark only at the
 * corners, and words as small as a menu's still read through it. */
#include "../src/crtfilter.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define W 1024
#define H 768
static uint32_t px[W * H];
static int bad;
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

int main(void)
{
	/* a menu's quiet words on its panel, and the white ones */
	static const int WORDS[3] = { 150, 154, 172 }, PANEL[3] = { 20, 23, 34 }, WHITE[3] = { 240, 240, 245 }, GRAY[3] = { 90, 90, 90 };
	bool even = true, gray = true, whole = true, corners = true, apart = true;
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
			if (b == CRT_BRIGHT_USUAL && through(0, 0, 24, 24, WHITE, -1) / (pow(240 / 255.0, 2.2)) < light)
				light = through(0, 0, 24, 24, WHITE, -1) / pow(240 / 255.0, 2.2);
		}
		crt_make(px, W, H, W * 4, look, &s, 0, CRT_BRIGHT_USUAL);
		for (i = 0; i < W * H; i++) if (px[i] >> 24 != 255) whole = false;
		for (j = 0; j < H - 24; j += 7) for (i = 0; i < W - 6; i += 5)
			if (px[j * W + i] != px[(j + 24) * W + i] || px[j * W + i] != px[j * W + i + 6]) whole = false;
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
	ck(light >= .8, "white stays white: four fifths of its light or more");
	for (look = 1; look < CRT_LOOKS; look++) {
		uint32_t h = 2166136261u;

		crt_make(px, W, H, W * 4, look, &CRT_LOOK[look].usual, 0, CRT_BRIGHT_USUAL);
		for (k = 0; k < W * 24; k++) h = (h ^ px[k]) * 16777619u;
		if (h == was) apart = false;
		was = h;
	}
	ck(apart, "each look is a look of its own");
	ck(crt_look_of("grille") == CRT_GRILLE && crt_look_of("no such") == CRT_OFF, "a look the card names, and one it doesn't have");
	printf(bad ? "%d FAILED\n" : "all ok\n", bad);
	return bad != 0;
}
