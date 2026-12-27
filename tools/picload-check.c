/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: covers read on a thread (src/picload.c), no display needed.
 *
 * New 2026-12-26. Browsing LaunchBox's covers froze ChaOS: a picture 3000
 * pixels a side was read in the loop that reads the buttons, whole. What must
 * hold: asking for one never waits; it comes back no larger than asked; a
 * download is kept at that size and the card's own file never touched; one
 * left behind neither waits nor leaves its file; one too large isn't read. */
#include "../src/picload.h"

#include <SDL_image.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("  FAIL: "); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void picture(const char *path, int w, int h, bool jpg)
{
	SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
	int x, y;

	for (y = 0; y < h; y++)
		for (x = 0; x < w; x++)
			((Uint32 *)(void *)((Uint8 *)s->pixels + y * s->pitch))[x] = 0xFF000000u | (Uint32)(x * 2654435761u ^ y * 40503u) >> 8;
	if (jpg) IMG_SaveJPG(s, path, 90); else IMG_SavePNG(s, path);
	SDL_FreeSurface(s);
}

static int wait_for(SDL_Surface **s)
{
	int got;

	while ((got = picload_poll(s)) == 0) SDL_Delay(2);
	return got;
}

static long bytes(const char *path)
{
	FILE *f = fopen(path, "rb");
	long n = -1;

	if (f) { fseek(f, 0, SEEK_END); n = ftell(f); fclose(f); }
	return n;
}

int main(void)
{
	char dir[] = "/tmp/chaos-picload-check-XXXXXX", p[200], q[200], cmd[260];
	SDL_Surface *s;
	Uint32 t0, whole;
	long w, h, was;
	int j;
	FILE *f;

	if (!mkdtemp(dir)) return 2;
	for (j = 0; j < 2; j++) {
		snprintf(p, sizeof p, "%s/big.%s", dir, j ? "jpg" : "png");
		picture(p, 2400, 3000, j);
		CHECK(picload_size(p, &w, &h) && w == 2400 && h == 3000, "its size from its first bytes, %s", p);

		/* the card's own: read smaller, the file as it was */
		was = bytes(p);
		t0 = SDL_GetTicks();
		CHECK(picload_start(p, 768, false), "started");
		CHECK(SDL_GetTicks() - t0 < 20, "asking waited %u ms", SDL_GetTicks() - t0);
		CHECK(!picload_start(p, 768, false), "one at a time");
		CHECK(wait_for(&s) == 1 && s && s->h == 768 && s->w == 614, "read at the drawn size");
		SDL_FreeSurface(s);
		CHECK(bytes(p) == was, "the card's own file was written over");

		/* a download: kept at the drawn size, and quick after */
		CHECK(picload_start(p, 768, true) && wait_for(&s) == 1, "read again");
		SDL_FreeSurface(s);
		CHECK((s = IMG_Load(p)) && s->h == 768, "a download kept at the drawn size");
		SDL_FreeSurface(s);
		CHECK(picload_poll(&s) == -1 && !s, "nothing asked for");
	}

	/* left behind: no wait, its file gone, the next one read */
	snprintf(p, sizeof p, "%s/left.png", dir);
	picture(p, 2400, 3000, false);
	t0 = SDL_GetTicks();
	SDL_FreeSurface(IMG_Load(p));
	whole = SDL_GetTicks() - t0;
	CHECK(picload_start(p, 768, true), "started, to be left");
	t0 = SDL_GetTicks();
	picload_abandon();
	CHECK(SDL_GetTicks() - t0 < 10 || SDL_GetTicks() - t0 < whole / 2, "leaving waited for it");
	snprintf(q, sizeof q, "%s/next.png", dir);
	picture(q, 300, 200, false);
	while (!picload_start(q, 768, true)) SDL_Delay(2);
	CHECK(access(p, F_OK) != 0, "the one left behind kept its file");
	CHECK(wait_for(&s) == 1 && s && s->w == 300 && s->h == 200, "a small one as it is");
	SDL_FreeSurface(s);

	/* left at any moment, its owner clearing up at once: nothing comes back
	 * (a rename after it did, one time in fourteen) */
	for (j = 0; j < 24; j++) {
		picture(p, 1200, 1500, false);
		while (!picload_start(p, 768, true)) SDL_Delay(1);
		SDL_Delay((Uint32)j * 6);
		picload_abandon();
		unlink(p);
		picload_stop();
		CHECK(access(p, F_OK) != 0, "left after %d ms, its file came back", j * 6);
	}

	/* a page that is no picture; one with no end; one too large (its size
	 * alone says so: it isn't read) */
	f = fopen(p, "wb"); fputs("<html>", f); fclose(f);
	CHECK(!picload_size(p, &w, &h), "a page has no size");
	CHECK(picload_start(p, 768, true) && wait_for(&s) == -1, "a page isn't a picture");
	CHECK(picload_start("/tmp/no such picture", 768, true) && wait_for(&s) == -1, "no file");
	f = fopen(p, "wb");
	fwrite("\x89PNG\r\n\x1a\n\0\0\0\rIHDR\0\0\x27\x10\0\0\x27\x10\x08\x06\0\0\0", 1, 29, f);
	fclose(f);
	CHECK(picload_size(p, &w, &h) && w == 10000 && h == 10000, "a large one's size");
	CHECK(picload_start(p, 768, true) && wait_for(&s) == -1, "too large to read");

	picload_start(q, 768, true);
	picload_stop();
	CHECK(picload_poll(&s) == -1, "stopped");
	snprintf(cmd, sizeof cmd, "rm -rf %s", dir);
	if (system(cmd) != 0) fails++;
	if (fails) return 1;
	printf("picload: ok, a cover is read beside the buttons, at the size it is drawn\n");
	return 0;
}
