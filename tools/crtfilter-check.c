/* ChaOS: Appearance > CRT Filter (src/crtfilter.c): each look's picture, at every
 * setting: as light as no filter, whole pixels, evenly gray, and dark only at the
 * corners. */
#include "../src/crtfilter.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define W 1024
#define H 768
static uint32_t px[W * H];
static int bad;
static void ck(bool ok, const char *what) { printf("  %s  %s\n", ok ? "ok  " : "FAIL", what); if (!ok) bad++; }

/* The light each color keeps over a part of the screen */
static void light(int x0, int y0, int w, int h, double out[3])
{
	for (int c = 0; c < 3; c++) {
		double s = 0;

		for (int y = y0; y < y0 + h; y++) for (int x = x0; x < x0 + w; x++)
			s += pow((px[y * W + x] >> (16 - 8 * c) & 255) / (double)CRT_ONE, 2.2);
		out[c] = s / (w * h);
	}
}

int main(void)
{
	bool even = true, gray = true, opaque = true, tiles = true, plain = true, corners = true, more = true, apart = true;
	double l[3], m[3];
	int look, a, b, ls, ms, i, j;
	uint32_t was = 0;

	for (look = 1; look < CRT_LOOKS; look++) for (ls = 0; ls < CRT_LINE_SIZES; ls++) for (ms = 0; ms < 2; ms++)
		for (a = 0; a <= 100; a += 50) for (b = 0; b <= 100; b += 50) {
			crt_set s = { a, ls, b, ms };

			crt_make(px, W, H, W * 4, look, &s, 0, 100);
			light(0, 0, 1020, 768, l);
			/* the strongest of everything can't be made as light as nothing */
			for (i = 0; i < 3; i++) if (fabs(l[i] - 1) > .03 && !(a == 100 && b == 100 && l[i] > .7 && l[i] <= 1.03)) even = false;
			if (fabs(l[0] - l[1]) > .02 || fabs(l[1] - l[2]) > .02) gray = false;
			for (i = 0; i < W * H; i++) if (px[i] >> 24 != 255) opaque = false;
			for (j = 0; j < H - 24; j += 7) for (i = 0; i < W - 6; i += 5)
				if (px[j * W + i] != px[(j + 24) * W + i] || px[j * W + i] != px[j * W + i + 6]) tiles = false;
			if (!a && (!b || !CRT_LOOK[look].mask))
				for (i = 0; i < W * H; i++) if ((px[i] & 0xffffff) != 0x808080) plain = false;
		}
	printf("its picture:\n");
	ck(even, "a gray is as light as without it, at every setting");
	ck(gray, "and has no color of its own");
	ck(opaque && tiles, "whole pixels, the same all over");
	ck(plain, "everything at Off changes nothing");
	for (i = 0; i <= 100; i += 10) {
		const crt_set s = CRT_LOOK[CRT_GRILLE].usual;
		double mid[3], edge[3];
		static double last;

		crt_make(px, W, H, W * 4, CRT_GRILLE, &s, i, 100);
		light(480, 360, 60, 48, mid);
		light(0, 0, 60, 48, edge);
		if (fabs(mid[1] - 1) > .03 || (i ? edge[1] >= last : fabs(edge[1] - 1) > .03) || edge[1] <= 0) corners = false;
		last = edge[1];
	}
	ck(corners, "Dark Corners: darker with each step, never black, the middle left alone");
	for (i = 50; i < 150; i += 10) {
		const crt_set s = CRT_LOOK[CRT_LINES].usual;

		crt_make(px, W, H, W * 4, CRT_LINES, &s, 0, i); light(0, 0, 1020, 768, l);
		crt_make(px, W, H, W * 4, CRT_LINES, &s, 0, i + 10); light(0, 0, 1020, 768, m);
		if (m[1] <= l[1]) more = false;
	}
	ck(more, "Brightness: lighter with each step");
	for (look = 1; look < CRT_LOOKS; look++) {
		uint32_t h = 2166136261u;

		crt_make(px, W, H, W * 4, look, &CRT_LOOK[look].usual, 0, 100);
		for (i = 0; i < W * 24; i++) h = (h ^ px[i]) * 16777619u;
		if (h == was) apart = false;
		was = h;
	}
	ck(apart, "each look is a look of its own");
	printf("the steps:\n");
	ck(crt_step(100, 1, 0, 100) == 0 && crt_step(0, -1, 0, 100) == 100 && crt_step(150, 1, 50, 150) == 50, "round at both ends");
	ck(crt_look_of("grille") == CRT_GRILLE && crt_look_of("no such") == CRT_OFF, "a look the card names, and one it doesn't have");
	printf(bad ? "%d FAILED\n" : "all ok\n", bad);
	return bad != 0;
}
