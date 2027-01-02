/* SPDX-License-Identifier: GPL-3.0-or-later */
/* What does MENU > Controls actually say?
 *
 *     make check-controls
 *
 * The page exists to be the one place on the device that lists every button.
 * That is a property a machine can hold: every button the Brick has is named
 * on some page, no page names one twice, and no page invents one the device
 * does not have. A page that quietly dropped SELECT would still draw, still
 * look right, and be the one thing this feature was built to prevent.
 *
 * The rest is what the rows have to be to fit: a name and something it does,
 * kept short enough not to scroll.
 *
 * No SDL, no device.
 */
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "../src/controls.h"

static int fails;

static void ck(int cond, const char *what)
{
	if (!cond) { printf("  FAIL %s\n", what); fails++; }
}

/* The Brick's front function keys are FUNCTION with the volume keys on the
 * Pixel 2 (ctl_set_fn_volume): each device's pages name its own, and never
 * the other's. L2+R2 is the Pixel 2's battery level (ctl_set_battery_lights),
 * which the Brick has no lights for. */
static bool pixel, pro;

/* Rows of TEXT a console's page can have - its buttons, any note, and the footer -
 * before the panel runs out (measured 2026-09-19 and 2026-09-20). */
#define PAGE_MAX 6

/* A note runs the panel's width and is cut at about here: "On Genesis and
 * SNES, X and Y are the pad's own buttons" showed thirty characters of
 * fifty-four in a shot on 2026-09-19. */
#define NOTE_MAX 30

/* Characters, not bytes: the pager's arrows are three bytes each */
static int u8len(const char *s)
{
	int n = 0;
	for (; *s; s++) if (((unsigned char)*s & 0xc0) != 0x80) n++;
	return n;
}

/* ChaOS: every control there is, by where it works (the maintainer, 2027-01-02: "make
 * sure all controls are covered"): each on its page, said once there, and every button
 * the device has lit on its picture by some row. */
static bool has(ctl_page p, ctl_dir d, const char *label)
{
	menu_row rows[CTL_MAX_ROWS];
	int n = ctl_rows(p, d, rows), i;

	for (i = 0; i < n; i++) if (!strcmp(rows[i].label, label)) return true;
	return false;
}

static void every_control(void)
{
	static const struct { ctl_page p; const char *label; bool pro; } WANT[] = {
		{ CTL_FRONT, "D-pad", 0 }, { CTL_FRONT, "Sticks", 1 }, { CTL_FRONT, "A/B", 0 }, { CTL_FRONT, "X/Y", 0 }, { CTL_FRONT, "F1/F2", 0 },
		{ CTL_FRONT, "MENU", 0 }, { CTL_FRONT, "SELECT/START", 0 },
		{ CTL_SIDES, "L1/R1", 0 }, { CTL_SIDES, "L2/R2", 0 }, { CTL_SIDES, "Volume", 0 }, { CTL_SIDES, "Mute switch", 0 }, { CTL_SIDES, "POWER", 0 }, { CTL_SIDES, "Home", 1 },
		{ CTL_ANYWHERE, "SELECT/START", 0 }, { CTL_ANYWHERE, "MENU", 0 }, { CTL_ANYWHERE, "MENU+Volume", 0 }, { CTL_ANYWHERE, "MENU+X", 0 }, { CTL_ANYWHERE, "POWER", 0 }, { CTL_ANYWHERE, "Home", 1 },
		{ CTL_MOVING, "Left/Right", 0 }, { CTL_MOVING, "Up/Down", 0 }, { CTL_MOVING, "L1/R1", 0 }, { CTL_MOVING, "L2/R2", 0 }, { CTL_MOVING, "Left stick", 1 },
		{ CTL_SHELF, "A", 0 }, { CTL_SHELF, "B", 0 }, { CTL_SHELF, "X", 0 }, { CTL_SHELF, "Y", 0 }, { CTL_SHELF, "MENU", 0 }, { CTL_SHELF, "F1 or F2", 0 },
		{ CTL_MENUS, "Up/Down", 0 }, { CTL_MENUS, "Left/Right", 0 }, { CTL_MENUS, "A", 0 }, { CTL_MENUS, "B", 0 }, { CTL_MENUS, "MENU", 0 }, { CTL_MENUS, "F1 or F2", 0 },
		{ CTL_GAME, "MENU", 0 }, { CTL_GAME, "MENU+SELECT", 0 }, { CTL_GAME, "MENU+F1", 0 }, { CTL_GAME, "F1", 0 }, { CTL_GAME, "F2", 0 }, { CTL_GAME, "POWER", 0 },
		{ CTL_STATES, "MENU+R1", 0 }, { CTL_STATES, "MENU+L1", 0 }, { CTL_STATES, "MENU+Left/Right", 0 },
		{ CTL_GAMEMENU, CTL_PEEK_NAME, 0 }, { CTL_GAMEMENU, "B", 0 }, { CTL_GAMEMENU, "MENU", 0 }, { CTL_GAMEMENU, "F1 or F2", 0 }, { CTL_GAMEMENU, "SELECT/START", 0 },
		{ CTL_PORTS, "SELECT+START", 0 }, { CTL_PORTS, "POWER", 0 }, { CTL_PORTS, "B/A", 0 }, { CTL_PORTS, "Y/X", 0 },
		{ CTL_MUSE, "A", 0 }, { CTL_MUSE, "B", 0 }, { CTL_MUSE, "X", 0 }, { CTL_MUSE, "Y", 0 }, { CTL_MUSE, "L1/R1", 0 }, { CTL_MUSE, "Left/Right", 0 }, { CTL_MUSE, "F1+F2", 0 },
		{ CTL_MUSELIST, "A", 0 }, { CTL_MUSELIST, "X", 0 }, { CTL_MUSELIST, "L1/R1", 0 }, { CTL_MUSELIST, "L2/R2", 0 }, { CTL_MUSELIST, "MENU", 0 }, { CTL_MUSELIST, "SELECT/START", 0 }, { CTL_MUSELIST, "F1 or F2", 0 },
		{ CTL_BOOK, "A", 0 }, { CTL_BOOK, "B", 0 }, { CTL_BOOK, "X", 0 }, { CTL_BOOK, "Y", 0 }, { CTL_BOOK, "L1/R1", 0 }, { CTL_BOOK, "Left/Right", 0 }, { CTL_BOOK, "Up/Down", 0 },
	};
	char msg[160];
	unsigned lit = 0, device = 0;
	int p, d, i, j;

	printf("every control there is\n");
	if (!pixel) for (i = 0; i < (int)(sizeof WANT / sizeof *WANT); i++) for (d = CTL_HORIZONTAL; d <= CTL_CUBIC; d++) {
		snprintf(msg, sizeof msg, "%s: %s, %s", ctl_page_name(WANT[i].p), WANT[i].label, WANT[i].pro ? "the Brick Pro's alone" : "there");
		ck(has(WANT[i].p, (ctl_dir)d, WANT[i].label) == (pro || !WANT[i].pro), msg);
	}
	for (p = 0; p < CTL_PAGES; p++) for (d = CTL_HORIZONTAL; d <= CTL_CUBIC; d++) {
		menu_row rows[CTL_MAX_ROWS];
		int n = ctl_rows((ctl_page)p, (ctl_dir)d, rows);

		snprintf(msg, sizeof msg, "%s: %d rows, and %d fit beside the picture", ctl_page_name((ctl_page)p), n, CTL_PAGE_MOST);
		ck(n > 0 && n <= CTL_PAGE_MOST, msg);
		for (i = 0; i < n; i++) {
			const unsigned on = ctl_lit(rows[i].label);

			snprintf(msg, sizeof msg, "%s: \"%s\" lights nothing on the picture", ctl_page_name((ctl_page)p), rows[i].label);
			ck(on != 0, msg);
			lit |= on;
			snprintf(msg, sizeof msg, "%s: \"%s\" says nothing", ctl_page_name((ctl_page)p), rows[i].label);
			ck(rows[i].value && rows[i].value[0], msg);
			snprintf(msg, sizeof msg, "%s: \"%s\" is a button this device hasn't", ctl_page_name((ctl_page)p), rows[i].label);
			ck(pro || !(on & (1u << HWT_L3 | 1u << HWT_R3 | 1u << HWT_HOME)), msg);
			ck(strncmp(rows[i].label, "M1", 2) && strncmp(rows[i].label, "M2", 2), "M1 and M2 are the code's names, never a player's");
			ck(pixel || !strstr(rows[i].label, "FN"), "FUNCTION is the Pixel 2's");
			for (j = i + 1; j < n; j++) {
				snprintf(msg, sizeof msg, "%s names %s twice", ctl_page_name((ctl_page)p), rows[i].label);
				ck(strcmp(rows[i].label, rows[j].label) != 0, msg);
			}
		}
	}
	for (i = 0; i < HWT_COUNT; i++) if (pro || !hwtest_sticks_only(i)) device |= 1u << i;
	if (!pixel) ck(lit == (device | 1u << CTL_MUTE_BIT), "every button the device has, and its mute switch, is lit by some row");
	ck(ctl_lit("MENU+Left/Right") == (1u << HWT_MENU | 1u << HWT_LEFT | 1u << HWT_RIGHT) && ctl_lit("F1 or F2") == (1u << HWT_F1 | 1u << HWT_F2) &&
	   !ctl_lit("No such button"), "a few together light each of them");
}

/* UI Direction is the whole reason the shelf page takes one: the axes swap,
 * and in Cubic both are taken so there is no letter jump at all. */
static void direction_changes_the_shelf(void)
{
	menu_row h[CTL_MAX_ROWS], v[CTL_MAX_ROWS], c[CTL_MAX_ROWS];
	int nh = ctl_rows(CTL_MOVING, CTL_HORIZONTAL, h);
	int nv = ctl_rows(CTL_MOVING, CTL_VERTICAL, v);

	ctl_rows(CTL_MOVING, CTL_CUBIC, c);
	printf("the moving page follows UI Direction\n");
	ck(nh == nv, "horizontal and vertical list the same buttons");
	ck(!strcmp(h[0].label, "Left/Right") && !strcmp(h[0].value, "Along the shelf"), "horizontal moves along the row");
	ck(!strcmp(v[0].label, "Up/Down") && !strcmp(v[0].value, "Along the shelf"), "vertical moves up and down");
	ck(!strcmp(h[1].value, "The next shelf") && !strcmp(v[1].value, "The next shelf"), "and the other axis goes to the next shelf");
	ck(strstr(c[0].value, "console") && strstr(c[1].value, "game"), "Cubic takes both");
}

static void pages_are_named(void)
{
	int p, q;

	printf("the pages\n");
	for (p = 0; p < CTL_PAGES; p++) {
		ck(ctl_page_name((ctl_page)p) && ctl_page_name((ctl_page)p)[0],
		   "every page is named");
		for (q = p + 1; q < CTL_PAGES; q++)
			ck(strcmp(ctl_page_name((ctl_page)p), ctl_page_name((ctl_page)q)) != 0,
			   "two pages share a name");
	}
	/* Out of range reads as the first page rather than past the table. */
	ck(!strcmp(ctl_page_name((ctl_page)CTL_PAGES), ctl_page_name(CTL_FRONT)),
	   "a page number out of range is the first one");
}

/* ChaOS: the pager, and a console's Controls */
static void pagers_and_consoles(void)
{
	static const char *const BTN[CTL_CC_BUTTONS] = {
		"A", "B", "X", "Y", "L1", "R1", "L2", "R2", "Select", "Start"
	};
	ctl_console gb = { .rewind = false }, md = { .rewind = true };
	menu_row rows[CTL_MAX_ROWS];
	char msg[160];
	int i, p, n;

	printf("the pager\n");
	ck(!strncmp(ctl_pager("Moving", 0, 5), "Moving", 6), "the first page has no arrow left");
	ck(strstr(ctl_pager("Moving", 0, 5), "\xe2\x80\xba") != NULL, "and one right");
	ck(!strstr(ctl_pager("Anywhere", 4, 5), "\xe2\x80\xba") &&
	   strstr(ctl_pager("Anywhere", 4, 5), "\xe2\x80\xb9") != NULL, "the last, one left and none right");
	ck(strstr(ctl_pager("Shortcuts", 1, 3), "2 of 3") != NULL, "and where it is");

	printf("a console's Controls\n");
	for (i = 0; i < CTL_CC_BUTTONS; i++) {
		gb.button[i] = md.button[i] = BTN[i];
		gb.value[i] = i < 4 || i >= 8 ? "A" : "None";
		md.value[i] = "C";
	}
	/* MENU + F1, the mini player, made its eight shortcuts nine (2.9.7-test) */
	ck(ctl_console_pages(&gb) == 5, "six Game Boy buttons: two pages of them and three of shortcuts");
	/* 2.8.5-test: the three state chords made rewind's nine shortcuts three
	 * pages of three */
	ck(ctl_console_pages(&md) == 6, "ten Genesis buttons: three, and three of shortcuts (rewind on)");
	for (p = 0; p < ctl_console_pages(&md); p++) {
		int text = 0, live = 0;
		n = ctl_console_rows(&md, p, rows);
		for (i = 0; i < n; i++) {
			if (!rows[i].label) continue;
			text++;
			if (rows[i].live) live++;
			if (ROW_IS_NOTE(rows[i])) {
				snprintf(msg, sizeof msg, "page %d: its footer fits", p);
				ck(u8len(rows[i].label) <= NOTE_MAX, msg);
			}
		}
		snprintf(msg, sizeof msg, "page %d: %d rows of text, %d fit", p, text, PAGE_MAX);
		ck(text <= PAGE_MAX, msg);
		snprintf(msg, sizeof msg, "page %d: Button Mapping, first, is its one live row", p);
		ck(live == 1 && rows[0].live && rows[0].opens && !strcmp(rows[0].label, "Button Mapping"), msg);
	}
	{
		int pg, shot = 0, chords = 0;
		p = 0;
		for (pg = 3; pg < ctl_console_pages(&md); pg++) {
			n = ctl_console_rows(&md, pg, rows);
			for (i = 0; i < n; i++) {
				if (rows[i].label && !strcmp(rows[i].label, "F1")) p = 1;
				if (rows[i].label && !strcmp(rows[i].label, "MENU+X")) shot = 1;
				if (rows[i].label && (!strcmp(rows[i].label, "MENU+R1") ||
				                      !strcmp(rows[i].label, "MENU+L1") ||
				                      !strcmp(rows[i].label, "MENU+Left/Right"))) chords++;
			}
		}
		ck(p, "rewind on: F1 among the shortcuts");
		ck(shot, "MENU+X, the screenshot, among them");
		ck(chords == 3, "and the three state chords");
	}
	for (p = 0, i = 2; i < ctl_console_pages(&gb); i++) {
		int k;
		n = ctl_console_rows(&gb, i, rows);
		for (k = 0; k < n; k++) if (rows[k].label && !strcmp(rows[k].label, "F1")) p = 1;
	}
	ck(!p, "rewind off: no F1");
	n = ctl_console_rows(&gb, 0, rows);
	for (i = p = 0; i < n; i++)
		if (rows[i].value && !ROW_IS_NOTE(rows[i]) && !strcmp(rows[i].value, "None")) p = 1;
	ck(!p, "a button that does nothing is left out");
	ck(!strcmp(ctl_console_short("PCE", "TurboGrafx-16"), "TG-16") &&
	   !strcmp(ctl_console_short("SFC", "SNES"), "SNES"), "short names in headings");
}

/* A console's own page says F1 and F2 on every device that has them, the
 * Brick Pro too: added 2026-11-25, when the Pro's pages briefly said M1 and
 * M2, the name only the code uses. */
static void game_keys_by_device(void)
{
	ctl_console cc;
	menu_row r[CTL_MAX_ROWS];
	int n, i, f = 0, m = 0;

	memset(&cc, 0, sizeof cc);
	cc.rewind = true;
	printf("rewind and fast forward say F1 and F2\n");
	for (int pg = 0; pg < ctl_console_pages(&cc); pg++) {
		n = ctl_console_rows(&cc, pg, r);
		for (i = 0; i < n; i++) {
			if (!r[i].label || ROW_IS_NOTE(r[i])) continue;
			if (!strcmp(r[i].label, "F1") || !strcmp(r[i].label, "F2")) f++;
			if (!strncmp(r[i].label, "M1", 2) || !strncmp(r[i].label, "M2", 2)) m++;
		}
	}
	ck(f == 2 && m == 0, "a console's page says F1 and F2");
}

int main(void)
{
	printf("controls: what MENU > Controls says\n");
	pagers_and_consoles();
	pages_are_named();
	direction_changes_the_shelf();
	for (int d = 0; d < 3; d++) {
		pixel = d == 1;
		pro = d == 2;
		ctl_set_fn_volume(pixel);
		ctl_set_battery_lights(pixel);
		ctl_set_sticks(pro);
		ctl_set_home(pro ? "Fast Forward" : NULL);
		printf("on the %s:\n", pixel ? "Pixel 2" : pro ? "Brick Pro" : "Brick");
		every_control();
	}

	game_keys_by_device();

	if (fails) {
		printf("\n%d failure%s\n", fails, fails == 1 ? "" : "s");
		return 1;
	}
	printf("ok\n");
	return 0;
}
