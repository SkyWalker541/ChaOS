#include "crtfilter.h"

#include <math.h>
#include <string.h>

const crt_look CRT_LOOK[CRT_LOOKS] = {
	{ "off",      "Off",                "A television's screen over ChaOS's own", NULL, { 0, 0, 0, 0 } },
	{ "lines",    "Scanlines",          "The lines a television draws in", NULL, { 60, 0, 0, 0 } },
	{ "grille",   "Scanlines + Grille", "And its stripes of red, green and blue", "Grille", { 60, 0, 50, 0 } },
	{ "phosphor", "CRT Phosphor",       "Dots of red, green and blue, in turn", "Dots", { 60, 0, 60, 1 } },
	{ "arcade",   "Arcade",             "An arcade monitor's: bigger lines and slots", "Slots", { 80, 1, 60, 0 } },
};
const struct crt_size CRT_LINE_SIZE[CRT_LINE_SIZES] = { { "Fine", 3 }, { "Medium", 4 }, { "Large", 6 } };

int crt_look_of(const char *id)
{
	for (int i = 0; i < CRT_LOOKS; i++) if (!strcmp(id, CRT_LOOK[i].id)) return i;
	return CRT_OFF;
}

int crt_step(int now, int d, int least, int most)
{
	now += d * 10;
	return now > most ? least : now < least ? most : now;
}

/* One tile of it, as much light as each part of each pixel gives. Whole pixels,
 * always: a line or a stripe that fell between two would beat against the panel's
 * own. 6 across holds both sizes of a set of three; 24 down, two lines of each size. */
#define TW 6
#define TH 24
static float line_at(int size, int y)
{
	static const float FINE[3] = { .86f, 1, .04f }, MID[4] = { .62f, 1, .80f, .02f }, BIG[6] = { .50f, .88f, 1, .88f, .50f, .02f };

	return size == 0 ? FINE[y % 3] : size == 1 ? MID[y % 4] : BIG[y % 6];
}

/* Whether this pixel is the phosphor of color c: 1, or what spills to it */
static float mask_at(int look, const crt_set *s, int x, int y, int c)
{
	const int dot = s->mask_size ? 2 : 1, line = CRT_LINE_SIZE[s->line_size].px, row = y / line % 2;
	float v;

	if (look == CRT_PHOSPHOR) x += row * (s->mask_size ? 3 : 2);      /* every second row of dots set off */
	v = x / dot % 3 == c ? 1 : .05f;
	/* a slot's bar, across every second set of three, by turns */
	if (look == CRT_ARCADE && y % line == 0 && (x / (dot * 3) + row) % 2) v *= .40f;
	return v;
}

static float smooth(float a, float b, float v)
{
	v = (v - a) / (b - a);
	v = v < 0 ? 0 : v > 1 ? 1 : v;
	return v * v * (3 - 2 * v);
}

void crt_make(uint32_t *px, int w, int h, int pitch, int look, const crt_set *s, int corners, int bright)
{
	const float kl = (float)s->lines / 100, km = CRT_LOOK[look].mask ? (float)s->mask / 100 : 0;
	const float dark = .85f * (float)corners / 100;
	float t[TH][TW][3], sum = 0, even;
	int x, y, c;

	for (y = 0; y < TH; y++) for (x = 0; x < TW; x++) for (c = 0; c < 3; c++) {
		t[y][x][c] = (1 - kl + kl * line_at(s->line_size, y)) * (1 - km + km * mask_at(look, s, x, y, c));
		sum += t[y][x][c];
	}
	even = (float)(TH * TW * 3) / sum * (float)bright / 100;
	for (y = 0; y < TH; y++) for (x = 0; x < TW; x++) for (c = 0; c < 3; c++) {
		float v = powf(t[y][x][c] * even, 1 / 2.2f) * CRT_ONE;

		t[y][x][c] = v > 255 ? 255 : v;
	}
	for (y = 0; y < h; y++) {
		uint32_t *to = (uint32_t *)((uint8_t *)px + (size_t)y * (size_t)pitch);
		const float cy = (2.0f * (float)y + 1) / (float)h - 1;

		for (x = 0; x < w; x++) {
			const float *v = t[y % TH][x % TW];
			float e = 1;

			if (dark > 0) {
				const float cx = (2.0f * (float)x + 1) / (float)w - 1;
				const float xx = cx * cx, yy = cy * cy;

				/* dimmer away from the middle, and the glass turning away at its edge */
				e = (1 - dark * smooth(.35f, 2.0f, xx + yy)) * (1 - dark * .28f * xx * xx * xx * xx) *
				    (1 - dark * .28f * yy * yy * yy * yy);
			}
			to[x] = 0xff000000u | (uint32_t)(v[0] * e + .5f) << 16 | (uint32_t)(v[1] * e + .5f) << 8 |
			        (uint32_t)(v[2] * e + .5f);
		}
	}
}
