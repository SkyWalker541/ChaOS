/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: the Brick's lights, as the player has them. See lights.h. */
#include "lights.h"

#include <stdio.h>
#include <string.h>

/* The styles. Each is the whole device: the bar and the shoulders (the Brick
 * Pro's sticks, and its shoulders behind them) carry it, F1 and F2 are two
 * single lights and mostly keep still. */
#define Z(e, a, b, sp, br) { LFX_##e, sp, br, a, b }
#define C(...) __VA_ARGS__
#define STYLE(id, name, hint, ...) { id, name, hint, { __VA_ARGS__ } }
#define EVERY(bar, f, side, rear) \
	[LFX_BAR] = bar, [LFX_F1] = f, [LFX_F2] = f, [LFX_LEFT] = side, [LFX_RIGHT] = side, [LFX_REAR] = rear

const lights_style LIGHTS_STYLE[] = {
	STYLE("chaos", "ChaOS", "The logo's orange and cyan",
	      EVERY(C(Z(GRADIENT, 0xFF7A2F, 0x19B8D0, 5, 100)), C(Z(SOLID, 0xF4D8A8, 0, 5, 60)), C(Z(BLEND, 0xFF7A2F, 0x19B8D0, 4, 90)), C(Z(BLEND, 0xFF7A2F, 0x19B8D0, 4, 90)))),
	STYLE("white", "Soft White", "Warm and still",
	      EVERY(C(Z(SOLID, 0xFFD8A8, 0, 5, 80)), C(Z(SOLID, 0xFFD8A8, 0, 5, 70)), C(Z(SOLID, 0xFFD8A8, 0, 5, 80)), C(Z(SOLID, 0xFFD8A8, 0, 5, 80)))),
	STYLE("ember", "Ember", "A low fire",
	      EVERY(C(Z(EMBER, 0xFFA030, 0xE02800, 4, 100)), C(Z(EMBER, 0xFF8020, 0xC02000, 3, 80)), C(Z(EMBER, 0xFFA030, 0xE02800, 4, 100)), C(Z(EMBER, 0xFFA030, 0xE02800, 4, 90)))),
	STYLE("ocean", "Ocean", "Deep blue, and light moving on it",
	      EVERY(C(Z(COMET, 0x40F0E0, 0x0030A0, 2, 100)), C(Z(BREATHE, 0x0090E0, 0, 3, 80)), C(Z(BLEND, 0x00C8D8, 0x0038C0, 3, 100)), C(Z(BLEND, 0x00C8D8, 0x0038C0, 3, 90)))),
	STYLE("aurora", "Aurora", "Green to violet, slowly",
	      EVERY(C(Z(BLEND, 0x20F080, 0x8030F0, 2, 100)), C(Z(BLEND, 0x8030F0, 0x20F080, 2, 80)), C(Z(BLEND, 0x10C0A0, 0x6040F0, 3, 100)), C(Z(BLEND, 0x6040F0, 0x10C0A0, 3, 90)))),
	STYLE("synth", "Synthwave", "Pink to violet, cyan at the sides",
	      EVERY(C(Z(GRADIENT, 0xFF2090, 0x7020F0, 5, 100)), C(Z(PULSE, 0xFF2090, 0, 4, 90)), C(Z(BREATHE, 0x00D0FF, 0, 4, 100)), C(Z(BREATHE, 0x00D0FF, 0, 4, 90)))),
	STYLE("rainbow", "Rainbow", "Every color, moving across",
	      EVERY(C(Z(WAVE, 0xFF0000, 0, 5, 100)), C(Z(WAVE, 0xFF0000, 0, 5, 100)), C(Z(WAVE, 0xFF0000, 0, 5, 100)), C(Z(WAVE, 0xFF0000, 0, 5, 100)))),
	STYLE("arcade", "Arcade", "Lights up with every press",
	      EVERY(C(Z(PRESS, 0xFFF0C0, 0x380060, 5, 100)), C(Z(PRESS, 0xFFE000, 0x602000, 5, 100)), C(Z(PRESS, 0x00E0FF, 0x380060, 5, 100)), C(Z(PRESS, 0x00E0FF, 0x380060, 5, 100)))),
	STYLE("pocket", "Pocket", "The green of an old screen",
	      EVERY(C(Z(GRADIENT, 0xA0C010, 0x306820, 5, 90)), C(Z(SOLID, 0xC03070, 0, 5, 80)), C(Z(SOLID, 0x80A818, 0, 5, 80)), C(Z(SOLID, 0x80A818, 0, 5, 80)))),
	STYLE("starlight", "Starlight", "Glints on a dark blue",
	      EVERY(C(Z(SPARKLE, 0xE8F0FF, 0x081848, 4, 100)), C(Z(SPARKLE, 0xE8F0FF, 0x081848, 3, 80)), C(Z(SPARKLE, 0xE8F0FF, 0x081848, 4, 100)), C(Z(SPARKLE, 0xE8F0FF, 0x081848, 4, 90)))),
	STYLE("heart", "Heartbeat", "Two beats and a rest",
	      EVERY(C(Z(PULSE, 0xFF1030, 0, 5, 100)), C(Z(PULSE, 0xFF1030, 0, 5, 80)), C(Z(PULSE, 0xFF1030, 0, 5, 100)), C(Z(PULSE, 0xFF1030, 0, 5, 90)))),
	STYLE("night", "Night Light", "A dim amber, for the dark",
	      EVERY(C(Z(SOLID, 0xFF7810, 0, 5, 30)), C(Z(OFF, 0xFF7810, 0, 5, 30)), C(Z(SOLID, 0xFF7810, 0, 5, 25)), C(Z(OFF, 0xFF7810, 0, 5, 25)))),
};
const int LIGHTS_STYLES = (int)(sizeof LIGHTS_STYLE / sizeof *LIGHTS_STYLE);

static const struct { const char *name, *hint; bool a, b, speed; } EFFECT[LFX_EFFECTS] = {
	[LFX_OFF]      = { "Off",         "Dark",                                         false, false, false },
	[LFX_SOLID]    = { "Solid",       "One color, still",                             true,  false, false },
	[LFX_GRADIENT] = { "Gradient",    "The first color to the second, still",         true,  true,  false },
	[LFX_BREATHE]  = { "Breathe",     "In and out, like a breath",                    true,  false, true },
	[LFX_PULSE]    = { "Heartbeat",   "Two beats and a rest",                         true,  false, true },
	[LFX_BLEND]    = { "Blend",       "From one to the other and back",               true,  true,  true },
	[LFX_RAINBOW]  = { "Rainbow",     "Every color in turn, all together",            false, false, true },
	[LFX_WAVE]     = { "Wave",        "Every color, moving across the device",        false, false, true },
	[LFX_COMET]    = { "Comet",       "The first color runs along over the second",   true,  true,  true },
	[LFX_SPARKLE]  = { "Sparkle",     "Glints of the first color on the second",      true,  true,  true },
	[LFX_EMBER]    = { "Ember",       "A fire between the two colors",                true,  true,  true },
	[LFX_PRESS]    = { "On Press",    "The first color at each press, then the second", true, true, true },
	[LFX_PUSH]     = { "Stick",       "Goes to the first color as it is pushed",      true,  true,  false },
	[LFX_LEAN]     = { "Direction",   "The side you push it to lights up",           true,  true,  false },
	[LFX_LEVEL]    = { "Battery",     "As much of it lit as there is charge",         true,  false, false },
	[LFX_CHARGE]   = { "Charging",    "",                                             true,  false, true },
	[LFX_ONE]      = { "Test",        "",                                             true,  false, false },
};

const char *lights_effect_name(int e) { return e >= 0 && e < LFX_EFFECTS ? EFFECT[e].name : ""; }
const char *lights_effect_hint(int e) { return e >= 0 && e < LFX_EFFECTS ? EFFECT[e].hint : ""; }
bool lights_one_color(int e)  { return e >= 0 && e < LFX_EFFECTS && EFFECT[e].a; }
bool lights_two_colors(int e) { return e >= 0 && e < LFX_EFFECTS && EFFECT[e].b; }
bool lights_has_speed(int e)  { return e >= 0 && e < LFX_EFFECTS && EFFECT[e].speed; }

static bool offered(int zone, bool pro, int e)
{
	if (e == LFX_LEAN) return pro && (zone == LFX_LEFT || zone == LFX_RIGHT);      /* a ring of its own */
	if (e < 0 || e > LFX_LEVEL) return false;
	/* one light has nowhere for a gradient to go */
	if ((zone == LFX_F1 || zone == LFX_F2) && e == LFX_GRADIENT) return false;
	if (e == LFX_PUSH) return pro;
	return true;
}

int lights_effects(int zone, bool pro, int out[LFX_EFFECTS])
{
	int e, n = 0;

	for (e = 0; e <= LFX_LEVEL; e++) {
		if (offered(zone, pro, e)) out[n++] = e;
		if (e == LFX_PUSH && offered(zone, pro, LFX_LEAN)) out[n++] = LFX_LEAN;      /* beside the other one */
	}
	return n;
}

const char *lights_zone_name(int zone, bool pro)
{
	switch (zone) {
	case LFX_BAR:   return "Top Bar";
	case LFX_F1:    return "F1";
	case LFX_F2:    return "F2";
	case LFX_LEFT:  return pro ? "Left Stick" : "Left Shoulder";
	case LFX_RIGHT: return pro ? "Right Stick" : "Right Shoulder";
	case LFX_REAR:  return pro ? "Shoulders" : NULL;
	default:        return NULL;
	}
}

/* ---- colors ---------------------------------------------------------------- */

unsigned lights_hsv(int h, int s, int v)
{
	const int t = (h % 360 + 360) % 360, k = t / 60, f = t % 60;
	const int top = v * 255 / 100, low = top * (100 - s) / 100, up = low + (top - low) * f / 60, down = top - (top - low) * f / 60;
	const int R[6] = { top, down, low, low, up, top }, G[6] = { up, top, top, down, low, low }, B[6] = { low, low, up, top, top, down };

	return (unsigned)R[k] << 16 | (unsigned)G[k] << 8 | (unsigned)B[k];
}

void lights_to_hsv(unsigned rgb, int *h, int *s, int *v)
{
	const int r = (int)(rgb >> 16 & 255), g = (int)(rgb >> 8 & 255), b = (int)(rgb & 255);
	const int top = r > g ? (r > b ? r : b) : g > b ? g : b, low = r < g ? (r < b ? r : b) : g < b ? g : b, d = top - low;

	*v = (top * 100 + 127) / 255;
	*s = top ? (d * 100 + top / 2) / top : 0;
	if (!d) *h = 0;
	else if (top == r) *h = ((g - b) * 60 / d + 360) % 360;
	else if (top == g) *h = 120 + (b - r) * 60 / d;
	else *h = 240 + (r - g) * 60 / d;
}

unsigned lights_color(int row, int col)
{
	static const unsigned WHITE[LIGHTS_ROWS] = { 0xFFFFFF, 0xFFE8C8, 0xFFC880, 0xFF9838, 0xA0B8FF };
	static const short HUE[LIGHTS_COLS - 1] = { 0, 18, 34, 50, 85, 125, 165, 190, 218, 268, 318 };
	static const unsigned char SAT[LIGHTS_ROWS] = { 45, 75, 100, 100, 100 }, VAL[LIGHTS_ROWS] = { 100, 100, 100, 65, 35 };

	row = row < 0 ? 0 : row >= LIGHTS_ROWS ? LIGHTS_ROWS - 1 : row;
	if (col <= 0) return WHITE[row];
	return lights_hsv(HUE[(col > LIGHTS_COLS - 1 ? LIGHTS_COLS - 1 : col) - 1], SAT[row], VAL[row]);
}

/* ---- what is chosen --------------------------------------------------------- */

void lights_defaults(lights_cfg *c)
{
	memset(c, 0, sizeof *c);
	c->bright = 50;
	c->low = c->cheevo = true;
	c->charge = LIGHTS_CHARGE_BAR;
	memcpy(c->own, LIGHTS_STYLE[0].z, sizeof c->own);
}

const lights_zone *lights_zone_of(const lights_cfg *c, int zone)
{
	return c->style >= 0 && c->style < LIGHTS_STYLES ? &LIGHTS_STYLE[c->style].z[zone] : &c->own[zone];
}

void lights_set_zone(lights_cfg *c, int zone, const lights_zone *z, bool pro)
{
	int k;

	if (c->style >= 0 && c->style < LIGHTS_STYLES) memcpy(c->own, LIGHTS_STYLE[c->style].z, sizeof c->own);
	c->style = LIGHTS_OWN;
	for (k = 0; k < LFX_ZONES; k++) {
		if (zone != LFX_ZONES && k != zone) continue;
		c->own[k] = *z;
		if (offered(k, pro, z->effect)) continue;
		c->own[k].effect = LFX_SOLID;
		if (z->effect == LFX_LEAN) c->own[k].a = z->b;      /* what such a ring is, most of the time */
	}
}

int lights_zone_write(const lights_zone *z, char *out, size_t n)
{
	return snprintf(out, n, "%d %06X %06X %d %d", z->effect, z->a & 0xFFFFFF, z->b & 0xFFFFFF, z->speed, z->bright);
}

bool lights_zone_read(const char *s, lights_zone *z)
{
	int e, sp, br;
	unsigned a, b;

	if (!s || sscanf(s, "%d %x %x %d %d", &e, &a, &b, &sp, &br) != 5) return false;
	if (e < 0 || (e > LFX_LEVEL && e != LFX_LEAN) || a > 0xFFFFFF || b > 0xFFFFFF || sp < 1 || sp > 10 || br < 5 || br > 100) return false;
	*z = (lights_zone){ (unsigned char)e, (unsigned char)sp, (unsigned char)br, a, b };
	return true;
}

/* ---- what that asks for now ------------------------------------------------- */

/* The second of a pair made from one color: the same, deeper and a little round
 * the wheel, so a gradient or a comet is still one */
static unsigned beside(unsigned rgb)
{
	int h, s, v;

	lights_to_hsv(rgb, &h, &s, &v);
	return lights_hsv(h + 330, s < 60 && s > 8 ? s + 30 : s, v * 45 / 100);
}

/* A color as light: a pale or a dark one from a menu is taken up to full, so it
 * is that color and not a gray */
static unsigned as_light(unsigned rgb)
{
	int h, s, v;

	lights_to_hsv(rgb, &h, &s, &v);
	return lights_hsv(h, s > 8 && s < 90 ? s + (100 - s) / 2 : s, 100);
}

void lights_scene(const lights_cfg *c, const lights_now *now, bool pro, lfx_set out[LFX_ZONES])
{
	const bool charging = now->charging && c->charge != LIGHTS_CHARGE_NO && now->pct >= 0;
	const bool low = c->low && !now->charging && now->pct >= 0 && now->pct <= 10;
	const int all = now->game && c->games == LIGHTS_GAME_DIM ? c->bright * 2 / 5 : c->bright;
	const bool dark = now->game && c->games == LIGHTS_GAME_OFF;
	int k;

	memset(out, 0, sizeof *out * LFX_ZONES);
	if (!c->on) return;
	for (k = 0; k < LFX_ZONES; k++) {
		const lights_zone *z = lights_zone_of(c, k);
		lfx_set *o = &out[k];

		o->speed = 5;
		if (!lights_zone_name(k, pro)) continue;
		*o = (lfx_set){ z->effect, z->speed, (unsigned char)(z->bright * all * 255 / 10000), 0, z->a, z->b };
		if (!offered(k, pro, o->effect)) { if (o->effect == LFX_LEAN) o->a = o->b; o->effect = LFX_SOLID; }
		if (c->from != LIGHTS_FROM_STYLE) {
			o->a = as_light(c->from == LIGHTS_FROM_MENU ? now->menu : now->console);
			o->b = beside(o->a);
		}
		if (o->effect == LFX_LEVEL) o->level = (unsigned char)(now->pct < 0 ? 100 : now->pct > 100 ? 100 : now->pct);
		if (dark || o->effect == LFX_OFF) { o->effect = LFX_OFF; o->bright = 0; }
		if (o->effect != LFX_OFF && !o->bright) o->bright = 1;
	}
	/* what the player has to know goes over a style; over Off in games, only a
	 * battery about to run out */
	if (charging && !dark) {
		const int at = now->pct > 100 ? 100 : now->pct;
		const unsigned hue = now->full || at >= 100 ? 0x20FF50 : at > 20 ? 0x30E060 : 0xFF9010;

		for (k = 0; k < LFX_ZONES; k++) {
			if (!lights_zone_name(k, pro) || (k != LFX_BAR && c->charge != LIGHTS_CHARGE_ALL)) continue;
			out[k] = (lfx_set){ now->full || at >= 100 ? LFX_SOLID : LFX_CHARGE, 4, (unsigned char)(all * 255 / 100), (unsigned char)at, hue, 0 };
		}
	} else if (low) {
		out[LFX_BAR] = (lfx_set){ LFX_BREATHE, now->pct <= 5 ? 9 : 5, (unsigned char)((all < 30 ? 30 : all) * 255 / 100), 0, 0xFF1000, 0 };
	}
}

int lights_cheer(const lights_cfg *c, const lights_now *now, bool pro, lfx_set out[LFX_ZONES])
{
	const int all = c->bright < 30 ? 30 : c->bright;
	int k;

	memset(out, 0, sizeof *out * LFX_ZONES);
	if (!c->on || !c->cheevo || (now->game && c->games == LIGHTS_GAME_OFF)) return 0;
	for (k = 0; k < LFX_ZONES; k++)
		if (lights_zone_name(k, pro))
			out[k] = (lfx_set){ k == LFX_BAR ? LFX_COMET : LFX_SPARKLE, 10, (unsigned char)(all * 255 / 100), 0, 0xFFE890, 0xB05800 };
	return 3600;
}

int lights_text(const lfx_set s[LFX_ZONES], char *out, size_t n)
{
	size_t used = 0;
	int k;

	if (n) out[0] = '\0';
	for (k = 0; k < LFX_ZONES; k++) {
		int w;

		if (s[k].effect == LFX_OFF || !s[k].bright) continue;
		w = snprintf(out + used, n - used, "%d %d %06X %06X %d %d %d\n", k, s[k].effect, s[k].a, s[k].b, s[k].speed, s[k].bright, s[k].level);
		if (w < 0 || (size_t)w >= n - used) { out[used] = '\0'; break; }
		used += (size_t)w;
	}
	return (int)used;
}
