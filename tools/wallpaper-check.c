/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: Appearance > Wallpaper and Glow (src/wallpaper.c): which files are
 * pictures, how one is turned, cropped and made the screen's size, and that
 * every one that ships is there, the screen's own size, and credited to a theme. */
#include "../src/wallpaper.h"
#include "../src/cards.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int bad;
static void ck(bool ok, const char *what) { printf("  %s  %s\n", ok ? "ok  " : "FAIL", what); if (!ok) bad++; }

typedef struct { int w, h; uint32_t *px; } pic;
static const uint32_t *row(void *c, int y)
{
	pic *p = c;
	if (y < 0 || y >= p->h) { printf("  FAIL  row %d of %d asked for\n", y, p->h); exit(1); }
	return p->px + (size_t)y * p->w;
}

/* A picture whose four quarters are red, green, blue and white, as EXIF turn `t`
 * stores one that is seen that way */
static pic stored(int w, int h, int t)
{
	static const uint32_t Q[4] = { 0xFFFF0000, 0xFF00FF00, 0xFF0000FF, 0xFFFFFFFF };
	pic p = { t >= 5 ? h : w, t >= 5 ? w : h, NULL };
	int x, y;

	p.px = malloc((size_t)w * h * 4);
	for (y = 0; y < h; y++) for (x = 0; x < w; x++) {
		const uint32_t c = Q[(y >= h / 2) * 2 + (x >= w / 2)];
		int sx = x, sy = y;

		switch (t) {
		case 2: sx = w - 1 - x; break;
		case 3: sx = w - 1 - x; sy = h - 1 - y; break;
		case 4: sy = h - 1 - y; break;
		case 5: sx = y; sy = x; break;
		case 6: sx = y; sy = w - 1 - x; break;      /* needs a quarter turn right */
		case 7: sx = h - 1 - y; sy = w - 1 - x; break;
		case 8: sx = h - 1 - y; sy = x; break;
		}
		p.px[(size_t)sy * p.w + sx] = c;
	}
	return p;
}

static bool near(uint32_t c, int r, int g, int b)
{
	return abs((int)(c >> 16 & 255) - r) < 3 && abs((int)(c >> 8 & 255) - g) < 3 && abs((int)(c & 255) - b) < 3;
}

int main(void)
{
	static char names[8][WALL_NAME];
	static uint32_t out[1024 * 768];
	char d[] = "/tmp/chaos-wall-XXXXXX", p[400], s[WALL_NAME];
	static const char *const F[] = { "b.PNG", "A.jpg", "c.jpeg", "._A.jpg", ".hidden.png", "notes.txt", "png", "d.webp" };
	unsigned char b[64] = { 0 };
	int i, w, h, t, x, y, cw, ch;
	bool ok, prog;

	printf("the folder:\n");
	if (!mkdtemp(d)) return 1;
	for (i = 0; i < 8; i++) { FILE *f; snprintf(p, sizeof p, "%s/%s", d, F[i]); if ((f = fopen(p, "w"))) fclose(f); }
	i = wall_list(d, names, 8);
	ck(i == 3 && !strcmp(names[0], "A.jpg") && !strcmp(names[1], "b.PNG") && !strcmp(names[2], "c.jpeg"), "its pictures A to Z, without a Mac's ._ twins or anything else");
	ck(wall_list(d, names, 2) == 2, "no more than there is room for");
	for (i = 0; i < 8; i++) { snprintf(p, sizeof p, "%s/%s", d, F[i]); unlink(p); }
	ck(wall_list(d, names, 8) == 0, "an empty folder");
	rmdir(d);
	ck(wall_list(d, names, 8) == 0, "no folder");
	wall_label("My trip.to.Rome.jpg", s, sizeof s); ck(!strcmp(s, "My trip.to.Rome"), "a name less its extension");
	wall_label(WALL_OURS "Deep Space.png", s, sizeof s); ck(!strcmp(s, "Deep Space"), "and ChaOS's own by its name");

	printf("what a file is:\n");
	memcpy(b, "\x89PNG\r\n\x1a\n\0\0\0\rIHDR\0\0\x04\0\0\0\x03\0", 24);
	ck(wall_peek(b, 24, &w, &h, &t, &prog) && w == 1024 && h == 768 && t == 1 && !prog, "a PNG's size");
	ck(!wall_peek(b, 20, &w, &h, &t, &prog), "a PNG cut short");
	{
		static const unsigned char J[] = { 0xFF, 0xD8, 0xFF, 0xE1, 0, 34, 'E', 'x', 'i', 'f', 0, 0, 'M', 'M', 0, 42, 0, 0, 0, 8, 0, 1,
			0x01, 0x12, 0, 3, 0, 0, 0, 1, 0, 6, 0, 0, 0, 0, 0, 0, 0xFF, 0xC2, 0, 11, 8, 0x0B, 0xD0, 0x0F, 0xC0, 1, 1, 0x11, 0 };
		size_t n;

		ck(wall_peek(J, sizeof J, &w, &h, &t, &prog) && w == 4032 && h == 3024 && t == 6 && prog, "a phone's JPEG: its size, that it is on its side, and progressive");
		for (ok = true, n = 0; n < 45; n++) {      /* every length, in a block of just that much (the address checker) */
			unsigned char *c = malloc(n ? n : 1);
			memcpy(c, J, n);
			if (wall_peek(c, n, &w, &h, &t, &prog)) ok = false;
			free(c);
		}
		ck(ok, "one cut short anywhere is refused, and nothing past its end read");
		for (i = 0; i < 200000; i++) {             /* and damage */
			unsigned char c[sizeof J];
			int k;

			memcpy(c, J, sizeof J);
			for (k = 0; k < 3; k++) c[2 + rand() % (sizeof J - 2)] = (unsigned char)rand();
			if (wall_peek(c, sizeof c, &w, &h, &t, &prog) && (w < 1 || h < 1 || t < 1 || t > 8)) ok = false;
		}
		ck(ok, "nor anything damaged");
	}

	printf("made the screen's size:\n");
	wall_crop(4032, 3024, 1024, 768, &x, &y, &cw, &ch); ck(!x && !y && cw == 4032 && ch == 3024, "the screen's shape: all of it");
	wall_crop(1920, 1080, 1024, 768, &x, &y, &cw, &ch); ck(x == 240 && !y && cw == 1440 && ch == 1080, "a wide one: its middle");
	wall_crop(1080, 1920, 1024, 768, &x, &y, &cw, &ch); ck(!x && y == 555 && cw == 1080 && ch == 810, "a tall one: its middle");
	wall_crop(1, 5000, 1024, 768, &x, &y, &cw, &ch); ck(cw == 1 && ch == 1, "one pixel wide");
	for (t = 1; t <= 8; t++) {
		static const int Z[][2] = { { 2048, 1536 }, { 1030, 771 }, { 160, 144 }, { 1024, 768 } };
		char say[80];

		for (ok = true, i = 0; i < 4; i++) {
			pic q = stored(Z[i][0], Z[i][1], t);
			const int k = wall_shade(384, 768);

			ok = ok && k == 256 && wall_make(row, &q, q.w, q.h, t, 0xFF000000, out, 1024, 768, true) &&
			     near(out[300 * 1024 + 200], 255, 0, 0) && near(out[300 * 1024 + 800], 0, 255, 0) &&
			     near(out[470 * 1024 + 200], 0, 0, 255) && near(out[470 * 1024 + 800], 255, 255, 255);
			free(q.px);
		}
		snprintf(say, sizeof say, "the right way up from way %d, larger, smaller and the same", t);
		ck(ok, say);
	}
	{
		uint32_t one = 0x80FFFFFF;
		pic q = { 1, 1, &one };

		ck(wall_make(row, &q, 1, 1, 1, 0xFF000000, out, 1024, 768, true) && near(out[400 * 1024], 128, 128, 128), "one pixel, half see-through, on the ground given");
	}
	for (ok = true, y = 1; y < 768; y++) ok = ok && abs(wall_shade(y, 768) - wall_shade(y - 1, 768)) <= 2;
	ck(ok && wall_shade(767, 768) < 150 && wall_shade(767, 768) > 120 && wall_shade(0, 768) > 190, "darker at the top and the bottom, with no edge to it");

	printf("the steps:\n");
	for (ok = true, i = 0; i <= 100; i += 10) ok = ok && glow_step(glow_step(i, 1), -1) == i && glow_step(i, 1) <= 100;
	ck(ok && glow_step(100, 1) == 0 && glow_step(0, -1) == 100 && glow_step(33, 1) == 40, "Glow, ten at a time, round from 100% to Off");
	for (ok = true, i = 10; i <= 100; i += 10) ok = ok && wall_bright_step(wall_bright_step(i, 1), -1) == i && wall_bright_step(i, 1) <= 100 && wall_bright_step(i, 1) >= 10;
	ck(ok && wall_bright_step(100, 1) == 10 && wall_bright_step(10, -1) == 100, "the wallpaper's Brightness, 10% to 100%, never all black");

	printf("ChaOS's own:\n");
	for (ok = true, i = 0; i < WALLS_OURS; i++) {
		static unsigned char head[65536];
		FILE *f;
		size_t n;
		bool theme = false;
		int k;

		snprintf(p, sizeof p, "res/wallpapers/%s", WALLS[i].file);
		n = (f = fopen(p, "rb")) ? fread(head, 1, sizeof head, f) : 0;
		if (f) fclose(f);
		for (k = 0; k < CARD_SET_COUNT; k++) if (!strcmp(CARD_SETS[k].id, WALLS[i].theme)) theme = true;
		snprintf(s, sizeof s, WALL_OURS "%s", WALLS[i].file);
		if (!n || !wall_peek(head, n, &w, &h, &t, &prog) || w != 1024 || h != 768 || t != 1 || !theme || !wall_theme(s) || strcmp(wall_theme(s), WALLS[i].theme)) {
			printf("  FAIL  %s\n", p);
			ok = false;
		}
	}
	ck(ok && wall_list("res/wallpapers", names, 8) == 8, "each is there, 1024 by 768, for a theme there is");
	{
		static char all[WALL_MAX][WALL_NAME];

		ck(wall_list("res/wallpapers", all, WALL_MAX) == WALLS_OURS, "and none is there that isn't listed");
	}
	ck(!wall_theme("Deep Space.png"), "the player's own of the same name is the player's");
	if (bad) { printf("%d FAILED\n", bad); return 1; }
	printf("all ok\n");
	return 0;
}
