/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS Slider Test: does this device's slider switch read where ChaOS looks?
 *
 * A port, for the Brick Pro above all, whose switch nobody has tried
 * (plat_has_slider says none there): Control Center is to open on it. The
 * Brick's is the pin PH19, /sys/class/gpio/gpio243/value, 1 when down. Shown
 * large, with what an input device says of a switch (EV_SW) and, when the
 * kernel allows it, any other input pin that moved, so a switch on another
 * pin is found too. It only reads: no pin is set up or changed. Everything
 * goes to the port's log. Select+Start (ChaOS's) quits. */
#include <SDL.h>
#include <SDL_ttf.h>
#include <dirent.h>
#include <fcntl.h>
#include <linux/input.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

#define PIN "/sys/class/gpio/gpio243/value"
#define PIO 0x0300B000UL      /* the A133's pins, banks A up, 0x24 apart */
#define R_PIO 0x07022000UL    /* and bank L */
#define BANKS 9               /* A to H, then L */

static volatile sig_atomic_t stop;
static void on_term(int s) { (void)s; stop = 1; }

static volatile const uint32_t *map(unsigned long at)
{
	int fd = open("/dev/mem", O_RDONLY | O_SYNC | O_CLOEXEC);
	void *p;

	if (fd < 0) return NULL;
	p = mmap(NULL, 4096, PROT_READ, MAP_SHARED, fd, (off_t)at);
	close(fd);
	return p == MAP_FAILED ? NULL : p;
}

/* A bank's pins, only those set up as inputs (function 0 or an interrupt's) */
static uint32_t bank(volatile const uint32_t *b)
{
	uint32_t dat = b[4], in = 0;
	int i;

	for (i = 0; i < 32; i++) {
		unsigned f = b[i / 8] >> (i % 8 * 4) & 7;

		if (f == 0 || f == 6) in |= 1u << i;
	}
	return dat & in;
}

static void text(SDL_Renderer *r, TTF_Font *f, const char *s, int y, SDL_Color c)
{
	SDL_Surface *su;
	SDL_Texture *t;

	if (!f || !*s || !(su = TTF_RenderUTF8_Blended(f, s, c))) return;
	if ((t = SDL_CreateTextureFromSurface(r, su))) {
		SDL_RenderCopy(r, t, NULL, &(SDL_Rect){ (1024 - su->w) / 2, y, su->w, su->h });
		SDL_DestroyTexture(t);
	}
	SDL_FreeSurface(su);
}

int main(int argc, char **argv)
{
	const char *font = argc > 1 ? argv[1] : "font.ttf", *pin = getenv("SLIDER_PIN");
	SDL_Window *win;
	SDL_Renderer *r;
	TTF_Font *big, *mid, *small;
	volatile const uint32_t *pio = map(PIO), *rpio = map(R_PIO);
	uint32_t was[BANKS] = { 0 };
	int moved[BANKS][32] = { { 0 } }, ev[16], nev = 0, fd, last = -2, changes = 0, first = 1;
	char sw[96] = "", model[64] = "?", said[96];
	SDL_Color hi = { 61, 214, 255, 255 }, ok = { 120, 220, 130, 255 }, dim = { 150, 150, 162, 255 },
	          warn = { 255, 200, 60, 255 };
	Uint32 t0;

	signal(SIGTERM, on_term);
	signal(SIGINT, on_term);
	setvbuf(stdout, NULL, _IOLBF, 0);
	if (!pin || !*pin) pin = PIN;
	if ((fd = open("/proc/device-tree/model", O_RDONLY | O_CLOEXEC)) >= 0) {
		ssize_t n = read(fd, model, sizeof model - 1);

		model[n > 0 ? n : 0] = '\0';
		close(fd);
	}
	fd = open(pin, O_RDONLY | O_CLOEXEC);
	printf("slidertest: %s; %s %s; the other pins %s\n", model, pin, fd >= 0 ? "is there" : "is NOT there",
	       pio && rpio ? "can be read" : "can't be read");
	for (int i = 0; i < 16; i++) {
		char p[32], name[80] = "";
		unsigned long bits[SW_MAX / (8 * sizeof(long)) + 1] = { 0 };

		snprintf(p, sizeof p, "/dev/input/event%d", i);
		if ((ev[nev] = open(p, O_RDONLY | O_NONBLOCK | O_CLOEXEC)) < 0) continue;
		ioctl(ev[nev], EVIOCGNAME(sizeof name), name);
		if (ioctl(ev[nev], EVIOCGBIT(EV_SW, sizeof bits), bits) > 0 && bits[0]) {
			printf("slidertest: event%d (%s) has switches %lx\n", i, name, bits[0]);
			nev++;
		} else close(ev[nev]);
	}
	if (SDL_Init(SDL_INIT_VIDEO) != 0) { printf("slidertest: SDL_Init: %s\n", SDL_GetError()); return 1; }
	win = SDL_CreateWindow("ChaOS Slider Test", 0, 0, 1024, 768, SDL_WINDOW_FULLSCREEN);
	r = win ? SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC) : NULL;
	if (!r) { printf("slidertest: no renderer: %s\n", SDL_GetError()); return 1; }
	SDL_RenderSetLogicalSize(r, 1024, 768);
	TTF_Init();
	big = TTF_OpenFont(font, 150); mid = TTF_OpenFont(font, 36); small = TTF_OpenFont(font, 28);
	t0 = SDL_GetTicks();
	while (!stop) {
		SDL_Event e;
		struct input_event ie;
		char line[128], c = 0;
		int now = -1;

		while (SDL_PollEvent(&e)) if (e.type == SDL_QUIT) stop = 1;
		if (fd >= 0 && pread(fd, &c, 1, 0) == 1) now = c == '1';
		if (now != last) {
			printf("slidertest: %6.1f s: the slider reads %s\n", (SDL_GetTicks() - t0) / 1000.0,
			       now < 0 ? "nothing" : now ? "DOWN (1)" : "UP (0)");
			if (last != -2) changes++;
			last = now;
		}
		for (int i = 0; i < nev; i++)
			while (read(ev[i], &ie, sizeof ie) == (ssize_t)sizeof ie)
				if (ie.type == EV_SW) {
					snprintf(sw, sizeof sw, "Switch event: code %d is %d", ie.code, ie.value);
					printf("slidertest: %6.1f s: %s\n", (SDL_GetTicks() - t0) / 1000.0, sw);
				}
		for (int b = 0; pio && rpio && b < BANKS; b++) {
			uint32_t v = bank(b < 8 ? pio + b * 9 : rpio), d = first ? 0 : v ^ was[b];

			was[b] = v;
			for (int i = 0; i < 32; i++)
				if (d >> i & 1) {
					moved[b][i]++;
					printf("slidertest: %6.1f s: pin P%c%d is %d\n", (SDL_GetTicks() - t0) / 1000.0,
					       b < 8 ? 'A' + b : 'L', i, v >> i & 1);
				}
		}
		first = 0;
		SDL_SetRenderDrawColor(r, 18, 18, 24, 255);
		SDL_RenderClear(r);
		text(r, mid, "ChaOS Slider Test", 40, warn);
		text(r, small, "Move the slider up and down, three times", 100, dim);
		text(r, big, now < 0 ? "?" : now ? "DOWN" : "UP", 210, now < 0 ? warn : hi);
		snprintf(line, sizeof line, "Changed %d time%s", changes, changes == 1 ? "" : "s");
		text(r, mid, line, 410, dim);
		text(r, mid, changes >= 4 ? "It works: Control Center can use it" :
		     changes ? "Keep going..." : "If this never changes, the switch is somewhere else",
		     470, changes >= 4 ? ok : dim);
		text(r, small, sw, 540, dim);
		snprintf(said, sizeof said, "%s", "");
		for (int b = 0; b < BANKS; b++)
			for (int i = 0; i < 32; i++)
				if (moved[b][i] && strlen(said) < 80)
					snprintf(said + strlen(said), sizeof said - strlen(said), "%sP%c%d (%d)",
					         said[0] ? ", " : "Pins that moved: ", b < 8 ? 'A' + b : 'L', i, moved[b][i]);
		text(r, small, said, 585, dim);
		text(r, small, "Select + Start to finish", 690, dim);
		SDL_RenderPresent(r);
		SDL_Delay(8);
	}
	printf("slidertest: done, %d changes: %s. %s\n", changes,
	       changes >= 2 ? "the slider reads where ChaOS looks" : "it did NOT read there", said);
	fflush(stdout);
	SDL_Quit();
	return 0;
}
