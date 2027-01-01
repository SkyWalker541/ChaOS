/* SPDX-License-Identifier: GPL-2.0-or-later */
/* ChaOS: what the Brick's lights do, moment by moment.
 *
 * One file, compiled twice: into the kernel module that lights them
 * (dist/brick/plastron/source/brick-leds.c) and into the launcher, whose
 * picture of them on the Lights page is so what they are doing. Whole numbers
 * only and nothing included, as a kernel has neither floats nor a libc.
 *
 * 22 lights on one wire. Which is where is TrimUI's own (their kernel's
 * driver, 1.1.1 for the Brick Pro): the top bar's eight; F2, then F1; four on
 * the left and four on the right - the Brick's shoulders, the Brick Pro's
 * stick rings - and four more behind the Brick Pro's shoulders. */
#ifndef CHAOS_LIGHTFX_H
#define CHAOS_LIGHTFX_H

#define LFX_COUNT 22

enum { LFX_BAR, LFX_F1, LFX_F2, LFX_LEFT, LFX_RIGHT, LFX_REAR, LFX_ZONES };

enum {
	LFX_OFF,
	LFX_SOLID,       /* the first color */
	LFX_GRADIENT,    /* the first to the second, along the zone */
	LFX_BREATHE,     /* the first, in and out */
	LFX_PULSE,       /* a heart's two beats */
	LFX_BLEND,       /* the first to the second and back */
	LFX_RAINBOW,     /* every color in turn, all of them together */
	LFX_WAVE,        /* and moving across the device */
	LFX_COMET,       /* the first runs along over the second */
	LFX_SPARKLE,     /* glints of the first on the second */
	LFX_EMBER,       /* a fire between the two */
	LFX_PRESS,       /* the first at a button's press, fading to the second */
	LFX_PUSH,        /* the second at rest, the first as its stick is pushed */
	LFX_LEVEL,       /* as much of the zone as `level`, in the first */
	LFX_CHARGE,      /* the same, and filling the rest over and over */
	LFX_ONE,         /* light `level` of the zone alone: the Light Test */
	LFX_LEAN,        /* a stick's ring in the second, the side it is pushed to in the first
	                  * (last, as an effect is kept by its number) */
	LFX_EFFECTS
};

typedef struct {
	unsigned char effect;
	unsigned char speed;    /* 1 slow to 10 fast */
	unsigned char bright;   /* 0 to 255, as seen */
	unsigned char level;    /* 0 to 100 */
	unsigned a, b;          /* 0xRRGGBB */
} lfx_set;

/* What has been happening, for the two that answer to it */
typedef struct {
	unsigned now;           /* ms, as is the next: how long ago that was is now - pressed */
	unsigned pressed;
	int      any;           /* whether anything was ever pressed */
	int      push[2];       /* how far each stick is, 0 to 256 */
	int      lean[2][2];      /* and which way, right and down, each -256 to 256 */
} lfx_in;

static const struct { unsigned char at, n; } LFX_AT[LFX_ZONES] = {
	[LFX_BAR] = { 0, 8 }, [LFX_F1] = { 9, 1 }, [LFX_F2] = { 8, 1 },
	[LFX_LEFT] = { 10, 4 }, [LFX_RIGHT] = { 14, 4 }, [LFX_REAR] = { 18, 4 },
};

/* A stick's ring: which corner each of its four is at, right and down being
 * more. They are at the corners, not up, right, down and left, as the first
 * look at a real one showed, and this is their order on it: top left, bottom
 * left, bottom right, top right (the maintainer, 2027-01-01). [0] is the left
 * stick's, [1] the right's. */
static const signed char LFX_RING[2][4][2] = {
	{ { -1, -1 }, { -1, 1 }, { 1, 1 }, { 1, -1 } },
	{ { -1, -1 }, { -1, 1 }, { 1, 1 }, { 1, -1 } },
};

/* Where each is across the device, left to right, 0 to 255: what a wave or a
 * comet goes by, so one crosses the whole of it */
static const unsigned char LFX_X[LFX_COUNT] = {
	40, 65, 90, 115, 140, 165, 190, 215,   140, 115,   11, 11, 29, 29,   227, 227, 245, 245,   30, 50, 205, 225,
};

/* Whether an effect moves by itself, or answers to the buttons or a stick */
static inline int lfx_moves(int e)   { return (e >= LFX_BREATHE && e <= LFX_EMBER) || e == LFX_CHARGE; }
static inline int lfx_listens(int e) { return e == LFX_PRESS || e == LFX_PUSH || e == LFX_LEAN; }
static inline int lfx_sticks(int e)  { return e == LFX_PUSH || e == LFX_LEAN; }

/* `w` of 256 from a to b */
static inline unsigned lfx_mix(unsigned a, unsigned b, int w)
{
	unsigned rb = ((a & 0xFF00FF) * (unsigned)(256 - w) + (b & 0xFF00FF) * (unsigned)w) >> 8 & 0xFF00FF;
	unsigned g  = ((a & 0x00FF00) * (unsigned)(256 - w) + (b & 0x00FF00) * (unsigned)w) >> 8 & 0x00FF00;

	return rb | g;
}

/* The color wheel, 0 to 1535 */
static inline unsigned lfx_hue(unsigned h)
{
	const unsigned k = h % 1536, up = k & 255, down = 255 - up;

	switch (k >> 8) {
	case 0:  return 255u << 16 | up << 8;
	case 1:  return down << 16 | 255u << 8;
	case 2:  return 255u << 8 | up;
	case 3:  return down << 8 | 255u;
	case 4:  return up << 16 | 255u;
	default: return 255u << 16 | down;
	}
}

/* 0 to 256 and back over 1024, resting at either end as a breath does */
static inline int lfx_breath(unsigned t)
{
	unsigned x = t & 1023;

	x = x < 512 ? x >> 1 : (1023 - x) >> 1;
	return (int)(x * x * (768 - 2 * x) >> 16);
}

/* Any number, always the same one for the same two */
static inline unsigned lfx_dice(unsigned a, unsigned b)
{
	unsigned h = a * 374761393u + b * 668265263u;

	h = (h ^ h >> 13) * 1274126177u;
	return h ^ h >> 16;
}

/* How far round an effect is, 1024 to a turn that takes `ms` at speed 5: a
 * step of speed is a quarter more or less */
static inline unsigned lfx_turn(unsigned now, unsigned ms, int speed)
{
	static const unsigned short PCT[11] = { 100, 33, 42, 56, 75, 100, 133, 178, 237, 316, 421 };
	const unsigned each = ms * 100 / PCT[speed < 1 ? 1 : speed > 10 ? 10 : speed];   /* (never 0: ms is hundreds) */

	return now % each * 1024 / each;
}

/* One light's color, before its brightness: `i` of the `n` in zone `z` */
static inline unsigned lfx_color(const lfx_set *s, int z, int i, const lfx_in *in)
{
	const int n = LFX_AT[z].n, x = LFX_X[LFX_AT[z].at + i];
	unsigned t;
	int d;

	switch (s->effect) {
	case LFX_SOLID:    return s->a;
	case LFX_GRADIENT: return n > 1 ? lfx_mix(s->a, s->b, i * 256 / (n - 1)) : s->a;
	case LFX_BREATHE:  return lfx_mix(0, s->a, 10 + lfx_breath(lfx_turn(in->now, 4000, s->speed)) * 246 / 256);
	case LFX_PULSE:
		t = lfx_turn(in->now, 1600, s->speed);
		d = t < 200 ? lfx_breath(t * 1024 / 200) : t >= 260 && t < 520 ? lfx_breath((t - 260) * 1024 / 260) * 5 / 8 : 0;
		return lfx_mix(0, s->a, 20 + d * 236 / 256);
	case LFX_BLEND:    return lfx_mix(s->a, s->b, lfx_breath(lfx_turn(in->now, 6000, s->speed)));
	case LFX_RAINBOW:  return lfx_hue(lfx_turn(in->now, 12000, s->speed) * 3 / 2);
	case LFX_WAVE:     return lfx_hue(lfx_turn(in->now, 6000, s->speed) * 3 / 2 + 1536 - (unsigned)x * 3);
	case LFX_COMET:    /* a bright head and a tail, out of sight for a moment at the end */
		d = (int)(lfx_turn(in->now, 2400, s->speed) * 400 / 1024) - 20 - x;
		return lfx_mix(s->b, s->a, d < -18 || d > 110 ? 0 : d < 0 ? 256 + d * 256 / 18 : (110 - d) * (110 - d) * 256 / (110 * 110));
	case LFX_SPARKLE: {  /* each light has its own beat, and glints on one in three */
		const unsigned id = (unsigned)(LFX_AT[z].at + i), each = 300000u / (unsigned)(200 + 100 * s->speed) * 2;
		const unsigned at = in->now + lfx_dice(id, 7) % each, k = at / each, p = at % each * 1024 / each;

		return lfx_mix(s->b, s->a, lfx_dice(id, k) % 3 ? 0 : p < 128 ? (int)p * 2 : (int)(1023 - p) * 256 / 896);
	}
	case LFX_EMBER: {    /* between one chance brightness and the next, two sizes of it */
		const unsigned id = (unsigned)(LFX_AT[z].at + i), e1 = 2400u / (unsigned)(2 + s->speed), e2 = e1 * 3;
		const unsigned k1 = in->now / e1, k2 = in->now / e2;
		const int f1 = (int)(in->now % e1 * 256 / e1), f2 = (int)(in->now % e2 * 256 / e2);
		const int a1 = (int)(lfx_dice(id, k1) & 255), b1 = (int)(lfx_dice(id, k1 + 1) & 255);
		const int a2 = (int)(lfx_dice(id + 64, k2) & 255), b2 = (int)(lfx_dice(id + 64, k2 + 1) & 255);
		const int heat = ((a1 + (b1 - a1) * f1 / 256) + 2 * (a2 + (b2 - a2) * f2 / 256)) / 3;

		return lfx_mix(lfx_mix(0, s->b, 90 + heat * 166 / 256), s->a, heat * heat / 256);
	}
	case LFX_PRESS: {
		const unsigned ago = in->now - in->pressed, all = 5200u / (unsigned)(4 + s->speed);

		if (!in->any || ago >= all) return s->b;
		d = (int)((all - ago) * 256 / all);
		return lfx_mix(s->b, s->a, d * d / 256);
	}
	case LFX_PUSH:     /* (a zone with no stick of its own goes by whichever is pushed further) */
		d = z == LFX_LEFT ? in->push[0] : z == LFX_RIGHT ? in->push[1] : in->push[0] > in->push[1] ? in->push[0] : in->push[1];
		return lfx_mix(s->b, s->a, d < 0 ? 0 : d > 256 ? 256 : d);
	case LFX_LEAN: {   /* toward a corner, its light; up, down or to a side, the two there */
		const int *v = in->lean[z == LFX_RIGHT];
		const signed char *at = LFX_RING[z == LFX_RIGHT][i & 3];
		const int to = (at[0] * v[0] + at[1] * v[1]) * 181 / 256;

		d = (to - 20) * 256 / 130;      /* (181 is as far as it goes, halfway between two: all of it a little before) */
		return z != LFX_LEFT && z != LFX_RIGHT ? s->b : lfx_mix(s->b, s->a, d < 0 ? 0 : d > 256 ? 256 : d);
	}
	case LFX_LEVEL:
	case LFX_CHARGE:   /* in hundredths of a light; a zone of one says it by how bright it is */
		d = (int)s->level * n - i * 100;
		d = d < 0 ? 0 : d > 100 ? 100 : d;
		if (!i && d < 20) d = 20;
		if (s->effect == LFX_CHARGE && d < 100) {
			/* what isn't charged yet fills from the left, holds, and goes */
			const int head = (int)lfx_turn(in->now, 3200, s->speed) * (n * 100 + 150) / 1024 - i * 100;

			if (head > 0) {
				const int w = head > 100 ? 100 : head;

				if (w / 3 > d) d = w / 3;
			}
		}
		return lfx_mix(0, s->a, d * 256 / 100);
	case LFX_ONE:      return i == s->level ? s->a : 0;
	default:           return 0;
	}
}

/* How far a stick is, 0 to 256, from its two axes, each -256 to 256 of its own
 * way from rest to the end: near enough a length, past the little a stick
 * settles by, and all of it a little before the end, which no way round quite
 * reaches */
static inline int lfx_push(int x, int y)
{
	int d;

	if (x < 0) x = -x;
	if (y < 0) y = -y;
	d = (x > y ? x + y * 3 / 8 : y + x * 3 / 8) - 20;
	return d <= 0 ? 0 : d >= 224 ? 256 : d * 256 / 224;
}

/* The same as it is sent: squared, as a light's own brightness is even in
 * power where a picked color is even to the eye; and never past 110 of 255,
 * where TrimUI stops too. The least brightness there is, 5%, has 4 for the
 * whole of a color, not under one: what broke (the separate review) is that
 * orange, pink and white were all the same dim white down there. */
#define LFX_MOST  110
#define LFX_LEAST 4
static inline unsigned lfx_sent(unsigned c, int bright)
{
	/* 256ths of what the brightest of a color comes to */
	const unsigned k = LFX_LEAST * 256 + (LFX_MOST - LFX_LEAST) * 256 * ((unsigned)bright * (unsigned)bright) / 65025;
	unsigned o = 0, most = 0, at = 0;
	int i;

	if (!bright) return 0;
	for (i = 16; i >= 0; i -= 8) {
		const unsigned v = c >> i & 255;

		o |= (v * v / 255 * k / 255 + 128) >> 8 << i;
		if (v > most) { most = v; at = (unsigned)i; }
	}
	/* (a color that is there stays there, however dim) */
	return !o && most > 24 ? 1u << at : o;
}

#endif
