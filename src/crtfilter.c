#include "crtfilter.h"

#include <math.h>
#include <string.h>
#ifdef __aarch64__
#include <arm_neon.h>
#endif

const crt_look CRT_LOOK[CRT_LOOKS] = {
	{ "off",      "Off",                "An old TV look for ChaOS, never as you play", NULL, 1, { 0, 0, 0 } },
	{ "lines",    "Scanlines",          "Thin dark lines across the screen", NULL, 1, { 1, 1, 0 } },
	{ "grille",   "Scanlines + Grille", "With thin red, green and blue stripes", "Grille", 2, { 1, 1, 1 } },
	{ "phosphor", "CRT Phosphor",       "With tiny red, green and blue dots", "Dots", 2, { 1, 1, 1 } },
	{ "arcade",   "Arcade",             "Bigger lines, as on an arcade cabinet", "Slots", 2, { 2, 2, 1 } },
};
/* As strong as they go before color shows at the edges of small words, and as
 * large before the lines cut through them; and no finer or fainter than can be seen
 * on the Brick's 3.2 inches, 400 pixels to one, at arm's length. A color is two
 * pixels wide for that: one, and a set of three blends to gray */
const char *const CRT_STEP[CRT_STEPS] = { "Light", "Medium", "Strong" };
static const float LINES[CRT_STEPS] = { .35f, .50f, .65f }, MASK[CRT_STEPS] = { .25f, .40f, .55f };
const crt_step CRT_LINE_SIZE[CRT_LINE_SIZES] = { { "Fine", 3 }, { "Medium", 4 }, { "Large", 6 } };      /* pixels to a line */
const crt_step CRT_CORNER[CRT_CORNERS] = { { "Off", 0 }, { "Light", 25 }, { "Medium", 45 }, { "Strong", 65 } };
const crt_step CRT_BRIGHT[CRT_BRIGHTS] = { { "Soft", 85 }, { "Normal", 100 }, { "Bright", 115 } };      /* of the light without it */

int crt_look_of(const char *id)
{
	for (int i = 0; i < CRT_LOOKS; i++) if (!strcmp(id, CRT_LOOK[i].id)) return i;
	return CRT_OFF;
}

/* One tile of it, as much light as each part of each pixel gives. Whole pixels,
 * always: a line or a stripe that fell between two would beat against the panel's
 * own. 12 across holds two sets of three, as the slots take turns; 24 down, lines of each. */
#define TW 12
#define TH CRT_REPEATS
static float line_at(int size, int y)
{
	static const float FINE[3] = { .86f, 1, .04f }, MID[4] = { .62f, 1, .80f, .02f }, LARGE[6] = { .50f, .88f, 1, .88f, .50f, .02f };

	return size == 0 ? FINE[y % 3] : size == 1 ? MID[y % 4] : LARGE[y % 6];
}

/* Whether this pixel is the phosphor of color c: 1, or what spills to it */
static float mask_at(int look, const crt_set *s, int x, int y, int c)
{
	const int dot = CRT_LOOK[look].dot, line = CRT_LINE_SIZE[s->line_size].v, row = y / line % 2;
	float v;

	if (look == CRT_PHOSPHOR) x += row * 3;      /* every second row of dots set off */
	v = x / dot % 3 == c ? 1 : .05f;
	/* a slot's bar, across every second set of three, by turns */
	if (look == CRT_ARCADE && y % line == 0 && (x / (dot * 3) + row) % 2) v *= .40f;
	return v;
}

/* Four at a time, as both the Brick's processor and a computer's have it */
typedef float    four_f __attribute__((vector_size(16)));
typedef int32_t  four_i __attribute__((vector_size(16)));
typedef uint32_t four_u __attribute__((vector_size(16)));
typedef uint8_t  four_b __attribute__((vector_size(4)));

/* One pixel: its three colors, each of 65280, as light as `e` of 32768 */
static inline uint32_t lit(four_u v, uint32_t e)
{
	const four_b b = __builtin_convertvector((v * e + (1u << 22)) >> 23, four_b);

	return (uint32_t)b | 0xff000000u;
}

void crt_make(uint32_t *px, int w, int h, int pitch, int look, const crt_set *s, int corners, int bright)
{
	const float kl = LINES[s->lines], km = CRT_LOOK[look].mask ? MASK[s->mask] : 0;
	const float dark = .85f * (float)CRT_CORNER[corners].v / 100;
	float t[TH][TW][3], sum = 0, even;
	uint32_t q[TH][TW][3];
	four_u q4[TH][TW];
	int x, y, c;

	for (y = 0; y < TH; y++) for (x = 0; x < TW; x++) for (c = 0; c < 3; c++) {
		t[y][x][c] = (1 - kl + kl * line_at(s->line_size, y)) * (1 - km + km * mask_at(look, s, x, y, c));
		sum += t[y][x][c];
	}
	even = (float)(TH * TW * 3) / sum * (float)CRT_BRIGHT[bright].v / 100;
	for (y = 0; y < TH; y++) for (x = 0; x < TW; x++) for (c = 0; c < 3; c++) {
		float v = powf(t[y][x][c] * even, 1 / 2.2f) * CRT_ONE;

		t[y][x][c] = v > 255 ? 255 : v;
	}
	/* a line of the screen is a line of the tile, and the corners are the same four
	 * times over: made as ChaOS starts and as a game's menu opens, so quickly */
	for (y = 0; y < TH; y++) for (x = 0; x < TW; x++) for (c = 0; c < 3; c++) q[y][x][c] = (uint32_t)(t[y][x][c] * 256 + .5f);
	for (y = 0; y < TH; y++) for (x = 0; x < TW; x++) q4[y][x] = (four_u){ q[y][x][2], q[y][x][1], q[y][x][0], 0 };
	for (y = 0; y < h && !(dark > 0); y++) {
		uint32_t *to = (uint32_t *)((uint8_t *)px + (size_t)y * (size_t)pitch);

		if (y >= TH) { memcpy(to, (uint8_t *)px + (size_t)(y - TH) * (size_t)pitch, (size_t)w * 4); continue; }
		for (x = 0; x < w; x++) {
			const uint32_t *v = q[y][x % TW];

			to[x] = 0xff000000u | (v[0] + 128) >> 8 << 16 | (v[1] + 128) >> 8 << 8 | (v[2] + 128) >> 8;
		}
	}
	for (y = 0; dark > 0 && y < (h + 1) / 2; y++) {
		const float cy = (2.0f * (float)y + 1) / (float)h - 1, yy = cy * cy, ey = (1 - dark * .28f * yy * yy * yy * yy) * 32768;
		uint32_t *top = (uint32_t *)((uint8_t *)px + (size_t)y * (size_t)pitch), *foot = (uint32_t *)((uint8_t *)px + (size_t)(h - 1 - y) * (size_t)pitch);
		const four_u *qt = (const four_u *)q4[y % TH], *qf = (const four_u *)q4[(h - 1 - y) % TH];
		int l = 0, r = (w - 1) % TW;

		/* dimmer away from the middle, and the glass turning away at its edge: four
		 * pixels of it at a time, then each in the four corners */
		for (x = 0; x < (w + 1) / 2; x += 4) {
			const four_f at = { (float)x, (float)(x + 1), (float)(x + 2), (float)(x + 3) };
			const four_f cx = (2.0f * at + 1) / (float)w - 1, xx = cx * cx;
			four_f v = ((xx + yy) - .35f) / (2.0f - .35f);
			union { four_i v; int32_t of[4]; } e;
			int k;

			v = (four_f)((four_i)v & (v > 0));                                    /* 0 to 1 */
			v = (four_f)(((four_i)v & (v < 1)) | ((four_i)(four_f){ 1, 1, 1, 1 } & ~(v < 1)));
			v = v * v * (3 - 2 * v);
			e.v = __builtin_convertvector((1 - dark * v) * (1 - dark * .28f * xx * xx * xx * xx) * ey, four_i);
			for (k = 0; k < 4 && x + k < (w + 1) / 2; k++) {
				const uint32_t m = (uint32_t)e.of[k];
				const int a = x + k, b = w - 1 - a;

				top[a] = lit(qt[l], m);  top[b] = lit(qt[r], m);
				foot[a] = lit(qf[l], m); foot[b] = lit(qf[r], m);
				l = l == TW - 1 ? 0 : l + 1;
				r = r ? r - 1 : TW - 1;
			}
		}
	}
}

void crt_through(uint32_t *to, const uint32_t *from, const uint32_t *picture, int n)
{
	int i = 0;

#ifdef __aarch64__
	const uint32x4_t solid = vdupq_n_u32(0xff000000u);

	for (; i + 4 <= n; i += 4) {
		const uint8x16_t a = vreinterpretq_u8_u32(vld1q_u32(from + i)), b = vreinterpretq_u8_u32(vld1q_u32(picture + i));
		const uint8x8_t lo = vqshrn_n_u16(vmull_u8(vget_low_u8(a), vget_low_u8(b)), 7);

		vst1q_u32(to + i, vorrq_u32(vreinterpretq_u32_u8(vqshrn_high_n_u16(lo, vmull_high_u8(a, b), 7)), solid));
	}
#endif
	for (; i < n; i++) {
		uint32_t out = 0xff000000u;

		for (int c = 0; c < 24; c += 8) {
			const uint32_t v = (from[i] >> c & 255) * (picture[i] >> c & 255) >> 7;

			out |= (v > 255 ? 255 : v) << c;
		}
		to[i] = out;
	}
}
