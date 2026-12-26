/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: a picture read on a thread of its own. See picload.h. */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <SDL_image.h>
#include "artshrink.h"
#include "picload.h"

static struct {
	SDL_Thread  *th;        /* NULL: none in hand */
	char         path[512];
	int          max_px;
	bool         ours;
	SDL_atomic_t done, unwanted;
	SDL_Surface *got;       /* the thread's until `done` */
} g;

bool picload_size(const char *path, long *w, long *h)
{
	unsigned char b[26] = { 0 };
	FILE *f = fopen(path, "rb");
	bool ok = false;

	if (!f) return false;
	if (fread(b, 1, sizeof b, f) == sizeof b && !memcmp(b, "\x89PNG\r\n\x1a\n", 8)) {
		*w = (long)b[16] << 24 | b[17] << 16 | b[18] << 8 | b[19];
		*h = (long)b[20] << 24 | b[21] << 16 | b[22] << 8 | b[23];
		ok = true;
	} else if (b[0] == 0xFF && b[1] == 0xD8 && fseek(f, 2, SEEK_SET) == 0) {
		/* from marker to marker, to the frame's own (SOF0 to SOF15, less
		 * the three in there that are something else) */
		for (;;) {
			int c, m, len;

			if ((c = fgetc(f)) != 0xFF) break;
			while ((m = fgetc(f)) == 0xFF) { }
			if (m == EOF || (c = fgetc(f)) == EOF) break;
			len = c << 8;
			if ((c = fgetc(f)) == EOF) break;
			len |= c;
			if (m >= 0xC0 && m <= 0xCF && m != 0xC4 && m != 0xC8 && m != 0xCC) {
				if (fread(b, 1, 5, f) != 5) break;
				*h = b[1] << 8 | b[2];
				*w = b[3] << 8 | b[4];
				ok = true;
				break;
			}
			if (len < 2 || fseek(f, len - 2, SEEK_CUR) != 0) break;
		}
	}
	fclose(f);
	return ok;
}

static void read_it(void)
{
	SDL_Surface *s = NULL;
	Uint32 t0 = SDL_GetTicks();
	long w = 0, h = 0;

	if (picload_size(g.path, &w, &h) && (w < 1 || h < 1 || w > PICLOAD_MOST / h)) {
		fprintf(stderr, "cover: a picture of %ldx%ld is too large to read\n", w, h);
	} else if (!(s = IMG_Load(g.path))) {
		fprintf(stderr, "cover: a picture couldn't be read: %s\n", IMG_GetError());
	} else if (!SDL_AtomicGet(&g.unwanted) && (s->w > g.max_px || s->h > g.max_px)) {
		char tmp[sizeof g.path + 8];

		w = s->w;
		h = s->h;
		if ((s = art_reduce(s, g.max_px)) && g.ours && !SDL_AtomicGet(&g.unwanted)) {
			snprintf(tmp, sizeof tmp, "%s.small", g.path);
			if (IMG_SavePNG(s, tmp) != 0 || rename(tmp, g.path) != 0) unlink(tmp);
		}
		if (s) fprintf(stderr, "cover: %ldx%ld read as %dx%d in %u ms\n", w, h, s->w, s->h,
		               SDL_GetTicks() - t0);
	}
	/* left behind while it was written: put there after its owner had
	 * cleared up, it would stay */
	if (g.ours && SDL_AtomicGet(&g.unwanted)) unlink(g.path);
	g.got = s;
	SDL_AtomicSet(&g.done, 1);
}

static int reader(void *unused)
{
	(void)unused;
	SDL_SetThreadPriority(SDL_THREAD_PRIORITY_LOW);   /* the screen's loop first */
	read_it();
	return 0;
}

/* The thread's work over: joined, and what nobody wants let go */
static void reap(void)
{
	SDL_WaitThread(g.th, NULL);
	g.th = NULL;
	if (!SDL_AtomicGet(&g.unwanted)) return;
	SDL_FreeSurface(g.got);
	g.got = NULL;
	if (g.ours) unlink(g.path);
}

bool picload_start(const char *path, int max_px, bool ours)
{
	if (g.th) {
		if (!SDL_AtomicGet(&g.unwanted) || !SDL_AtomicGet(&g.done)) return false;
		reap();
	}
	if (strlen(path) >= sizeof g.path) return false;
	SDL_FreeSurface(g.got);
	g.got = NULL;
	strcpy(g.path, path);
	g.max_px = max_px;
	g.ours = ours;
	SDL_AtomicSet(&g.done, 0);
	SDL_AtomicSet(&g.unwanted, 0);
	if ((g.th = SDL_CreateThread(reader, "chaos-pic", NULL))) return true;
	read_it();              /* no thread to be had: here, rather than never */
	return true;
}

int picload_poll(SDL_Surface **out)
{
	*out = NULL;
	if (g.th) {
		if (SDL_AtomicGet(&g.unwanted)) return -1;
		if (!SDL_AtomicGet(&g.done)) return 0;
		reap();
	}
	*out = g.got;
	g.got = NULL;
	return *out ? 1 : -1;
}

void picload_abandon(void)
{
	if (g.th) {
		SDL_AtomicSet(&g.unwanted, 1);
		if (SDL_AtomicGet(&g.done)) reap();
	}
	if (!g.th) { SDL_FreeSurface(g.got); g.got = NULL; }
}

void picload_stop(void)
{
	picload_abandon();
	if (g.th) reap();
}
