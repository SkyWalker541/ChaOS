/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: the Lights settings (src/lights.c): what each asks of the lights, on
 * both devices, in every state the Brick can be in. The module's own side is
 * tools/brickleds-check.c, its rows on the pages are --menu-ids'. */
#include <stdio.h>
#include <string.h>

#include "lights.h"

static int bad;
#define CK(c, ...) do { if (!(c)) { printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); bad++; } } while (0)

int main(void)
{
	lights_cfg c, d;
	lights_now now = { .pct = 60, .menu = 0xFF7A2F, .console = 0x3DD6FF };
	lfx_set s[LFX_ZONES], t[LFX_ZONES];
	lights_zone z, y;
	char b[512], two[16];
	int i, k, pro, e[LFX_EFFECTS];

	lights_defaults(&c);
	CK(!c.on, "the lights start on: nothing changes for anyone who doesn't ask");
	lights_scene(&c, &now, true, s);
	CK(lights_text(s, b, sizeof b) == 0 && !b[0], "off isn't dark: %s", b);
	CK(!lights_cheer(&c, &now, true, s), "an achievement lights them while they are off");
	c.on = true;

	for (i = 0; i < LIGHTS_STYLES; i++) {
		for (k = 0; k < i; k++) CK(strcmp(LIGHTS_STYLE[i].id, LIGHTS_STYLE[k].id) && strcmp(LIGHTS_STYLE[i].name, LIGHTS_STYLE[k].name), "two styles are %s", LIGHTS_STYLE[i].id);
		CK(strcmp(LIGHTS_STYLE[i].id, "own"), "a style has the player's own's name");
		for (pro = 0; pro < 2; pro++) {
			c.style = i;
			lights_scene(&c, &now, pro, s);
			CK(s[LFX_BAR].bright && s[LFX_BAR].effect, "%s has no top bar", LIGHTS_STYLE[i].id);
			CK(pro || (!s[LFX_REAR].bright && !s[LFX_REAR].effect), "%s lights what a Brick hasn't", LIGHTS_STYLE[i].id);
			for (k = 0; k < LFX_ZONES; k++) CK(pro || s[k].effect != LFX_PUSH, "a stick's effect on a Brick, which has none");
		}
	}

	/* kept and read back, and nothing else taken for one */
	for (i = 0; i < LIGHTS_STYLES; i++) for (k = 0; k < LFX_ZONES; k++) {
		lights_zone_write(&LIGHTS_STYLE[i].z[k], b, sizeof b);
		CK(lights_zone_read(b, &y) && !memcmp(&y, &LIGHTS_STYLE[i].z[k], sizeof y), "\"%s\" isn't read back as it was", b);
	}
	{
		static const char *const NO[] = { "", "1", "99 FF0000 000000 5 50", "1 FF0000 000000 0 50", "1 FF0000 000000 5 0", "1 1FF0000 000000 5 50", "-1 FF0000 000000 5 50", "15 FF0000 000000 5 50" };

		z = y;
		for (i = 0; i < (int)(sizeof NO / sizeof *NO); i++) CK(!lights_zone_read(NO[i], &z) && !memcmp(&z, &y, sizeof z), "\"%s\" read as a light", NO[i]);
		CK(!lights_zone_read(NULL, &z), "nothing read as a light");
	}

	/* a change to one part makes the style the player's own, as it was but for that */
	lights_defaults(&c);
	c.on = true;
	c.style = 3;
	z = *lights_zone_of(&c, LFX_F1);
	z.a = 0x123456;
	lights_set_zone(&c, LFX_F1, &z, false);
	CK(c.style == LIGHTS_OWN && lights_zone_of(&c, LFX_F1)->a == 0x123456, "a change isn't kept");
	for (k = 0; k < LFX_ZONES; k++) CK(k == LFX_F1 || !memcmp(lights_zone_of(&c, k), &LIGHTS_STYLE[3].z[k], sizeof z), "and it changed part %d", k);
	z = (lights_zone){ LFX_GRADIENT, 5, 50, 1, 2 };
	lights_set_zone(&c, LFX_ZONES, &z, false);
	CK(c.own[LFX_BAR].effect == LFX_GRADIENT && c.own[LFX_F1].effect == LFX_SOLID && c.own[LFX_F1].a == 1, "a gradient given to F1's one light");

	/* what each part is offered */
	for (pro = 0; pro < 2; pro++) for (k = 0; k < LFX_ZONES; k++) {
		int n = lights_effects(k, pro, e), push = 0, lean = 0;

		for (i = 0; i < n; i++) {
			push |= e[i] == LFX_PUSH;
			lean |= e[i] == LFX_LEAN;
			CK(lights_effect_name(e[i])[0] && lights_effect_hint(e[i])[0], "effect %d has no words", e[i]);
			CK(e[i] != LFX_ONE && e[i] != LFX_CHARGE, "the test's effect is offered");
		}
		CK(lean == (pro && (k == LFX_LEFT || k == LFX_RIGHT)), "Direction offered where there is no ring: %d on %d", k, pro);
		CK(push == pro, "Stick offered on a %s: %d", pro ? "Pro" : "Brick", push);
	}

	/* Direction: the side a stick is pushed to, and no other; both at a corner;
	 * a ring at rest all its own color. Kept as it was picked, and a part with
	 * no ring has the ring's color */
	{
		static const struct { int x, y; const char *lit; } TO[] = {      /* top left, top right, bottom left, bottom right: where they are, not their order */
			{ 0, 0, "...." }, { 12, -15, "...." }, { 0, -256, "##.." }, { 256, 0, ".#.#" }, { 0, 256, "..##" }, { -256, 0, "#.#." },
			{ 181, -181, ".#.." }, { -181, 181, "..#." }, { -181, -181, "#..." }, { 181, 181, "...#" },
		};
		const lfx_set r = { LFX_LEAN, 5, 255, 0, 0xFF0000, 0x0000FF };
		char b2[64];
		lights_zone got;
		size_t t;

		for (t = 0; t < sizeof TO / sizeof *TO; t++) for (k = LFX_LEFT; k <= LFX_RIGHT; k++) {
			lfx_in in = { 0 };

			in.lean[k == LFX_RIGHT][0] = TO[t].x; in.lean[k == LFX_RIGHT][1] = TO[t].y;
			for (i = 0; i < 4; i++) {
				const unsigned got4 = lfx_color(&r, k, i, &in);

				const signed char *at = LFX_RING[k == LFX_RIGHT][i];

				CK(got4 == (TO[t].lit[(at[1] > 0) * 2 + (at[0] > 0)] == '#' ? 0xFF0000u : 0x0000FFu), "stick %d at %d, %d: light %d is %06X", k, TO[t].x, TO[t].y, i, got4);
				CK(lfx_color(&r, k == LFX_LEFT ? LFX_RIGHT : LFX_LEFT, i, &in) == 0x0000FF, "and the other stick's ring answered");
			}
		}
		/* each ring has a light in every corner, and a wave takes them by where they are */
		for (k = 0; k < 2; k++) {
			int had = 0, j;

			for (i = 0; i < 4; i++) had |= 1 << ((LFX_RING[k][i][1] > 0) * 2 + (LFX_RING[k][i][0] > 0));
			CK(had == 15, "stick %d has two lights in one corner", k);
			for (i = 0; i < 4; i++) for (j = 0; j < 4; j++)
				CK(LFX_RING[k][i][0] <= LFX_RING[k][j][0] || LFX_X[10 + k * 4 + i] > LFX_X[10 + k * 4 + j], "stick %d: across it isn't where its lights are", k);
		}
		z = (lights_zone){ LFX_LEAN, 5, 50, 0xFF0000, 0x0000FF };
		lights_zone_write(&z, b2, sizeof b2);
		CK(lights_zone_read(b2, &got) && !memcmp(&got, &z, sizeof z), "Direction isn't kept: %s", b2);
		lights_set_zone(&c, LFX_ZONES, &z, true);
		CK(c.own[LFX_LEFT].effect == LFX_LEAN && c.own[LFX_RIGHT].effect == LFX_LEAN && c.own[LFX_BAR].effect == LFX_SOLID && c.own[LFX_BAR].a == 0x0000FF, "copied to all");
	}

	/* whose colors */
	lights_defaults(&c);
	c.on = true;
	c.from = LIGHTS_FROM_CONSOLE;
	lights_scene(&c, &now, false, s);
	now.console = 0xFF4F5A;
	lights_scene(&c, &now, false, t);
	CK(s[LFX_BAR].a != t[LFX_BAR].a && s[LFX_BAR].a != s[LFX_BAR].b, "the console's color isn't followed");
	c.from = LIGHTS_FROM_MENU;
	lights_scene(&c, &now, false, s);
	CK(s[LFX_BAR].a != t[LFX_BAR].a, "the menu's color isn't followed");

	/* in games */
	now.game = true;
	c.from = LIGHTS_FROM_STYLE;
	lights_scene(&c, &now, false, t);
	c.games = LIGHTS_GAME_DIM;
	lights_scene(&c, &now, false, s);
	CK(s[LFX_BAR].bright && s[LFX_BAR].bright < t[LFX_BAR].bright, "not dimmer in a game");
	c.games = LIGHTS_GAME_OFF;
	lights_scene(&c, &now, false, s);
	CK(!lights_text(s, b, sizeof b), "lit in a game with that off: %s", b);
	now.game = false;
	lights_scene(&c, &now, false, s);
	CK(s[LFX_BAR].bright == t[LFX_BAR].bright, "and not back after it");

	/* low on battery, over it all but never with the lights off; and charging */
	now.game = true;
	for (now.pct = 0; now.pct <= 100; now.pct++) {
		now.charging = false;
		lights_scene(&c, &now, true, s);
		CK((s[LFX_BAR].bright > 0) == (now.pct <= 10), "at %d%% in a game the bar is %d", now.pct, s[LFX_BAR].bright);
		now.game = false;
		now.charging = true;
		now.full = now.pct == 100;
		lights_scene(&c, &now, true, s);
		CK(s[LFX_BAR].effect == (now.full ? LFX_SOLID : LFX_CHARGE) && (now.full || s[LFX_BAR].level == now.pct), "charging at %d%% isn't shown", now.pct);
		CK(s[LFX_F1].effect == c.own[LFX_F1].effect, "and F1 is taken for it too");
		now.game = true;
	}
	now.pct = -1;
	now.charging = true;
	now.game = false;
	lights_scene(&c, &now, true, s);
	CK(s[LFX_BAR].effect != LFX_CHARGE, "a battery that can't be read is shown");
	now.pct = 5;
	now.charging = false;
	c.low = false;
	lights_scene(&c, &now, true, s);
	CK(s[LFX_BAR].a != 0xFF1000, "Low Battery off, and shown");
	c.low = true;
	c.on = false;
	lights_scene(&c, &now, true, s);
	CK(!s[LFX_BAR].bright, "a low battery lights them while they are off");

	/* Off in games is off: no achievement, no charging, on any light */
	c.on = true;
	c.games = LIGHTS_GAME_OFF;
	c.charge = LIGHTS_CHARGE_ALL;
	now = (lights_now){ .game = true, .charging = true, .pct = 40, .menu = 0xFF7A2F, .console = 0x3DD6FF };
	lights_scene(&c, &now, true, s);
	CK(!lights_text(s, b, sizeof b) && !lights_cheer(&c, &now, true, s), "Off in games, and charging or an achievement lights them");
	now.game = false;
	CK(lights_cheer(&c, &now, true, s) > 0, "no achievement out of a game");
	c.charge = LIGHTS_CHARGE_BAR;

	/* a color is itself at the least brightness there is, and each step of it is
	 * more than the one before */
	{
		static const unsigned HUE[] = { 0xFF8000, 0xFFB000, 0xFF60A0, 0xFFC890, 0xFFFFFF, 0xFF0000 };
		unsigned was = 0;

		for (i = 0; i < 6; i++) for (k = 0; k < i; k++)
			CK(lfx_sent(HUE[i], 13) != lfx_sent(HUE[k], 13), "%06X and %06X are one color at 5%%: %06X", HUE[i], HUE[k], lfx_sent(HUE[i], 13));
		for (i = 5; i <= 100; i += 5) {
			const unsigned v = lfx_sent(0xFFFFFF, i * 255 / 100) & 255;

			CK(v >= was && v <= LFX_MOST && (v > was || i <= 15), "%d%% is %u, the one before %u", i, v, was);
			was = v;
		}
		CK(lfx_sent(0xFFFFFF, 255) == 0x6E6E6E && !lfx_sent(0xFFFFFF, 0) && !lfx_sent(0, 255), "the ends of it");
	}

	/* as text: whole lines, or none */
	c.on = true;
	lights_scene(&c, &now, true, s);
	CK(lights_text(s, b, sizeof b) > 0 && b[strlen(b) - 1] == '\n', "a scene with no end");
	CK(lights_text(s, two, sizeof two) == 0 && !two[0], "half a line in a small buffer: \"%s\"", two);

	/* colors there and back */
	for (i = 0; i < 360; i += 7) for (k = 20; k <= 100; k += 20) {
		int h, sa, v;

		lights_to_hsv(lights_hsv(i, k, 100), &h, &sa, &v);
		CK((h - i + 363) % 360 <= 6 && sa >= k - 2 && sa <= k + 2 && v == 100, "%d, %d comes back as %d, %d, %d", i, k, h, sa, v);
	}
	for (i = 0; i < LIGHTS_ROWS * LIGHTS_COLS; i++) for (k = 0; k < i; k++)
		CK(lights_color(i / LIGHTS_COLS, i % LIGHTS_COLS) != lights_color(k / LIGHTS_COLS, k % LIGHTS_COLS), "colors %d and %d are the same", k, i);
	CK(lights_color(-1, -1) && lights_color(99, 99), "a color past the last");

	d = c;
	(void)d;
	if (!bad) printf("ok: the lights do what their settings say\n");
	return bad != 0;
}
