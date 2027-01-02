/* SPDX-License-Identifier: GPL-3.0-or-later */
/* See controls.h. The pages, and nothing else. */
#include "controls.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

static bool fn_volume;        /* see ctl_set_fn_volume */
static bool battery_lights;   /* see ctl_set_battery_lights */
static bool sticks;           /* see ctl_set_sticks */

void ctl_set_fn_volume(bool on) { fn_volume = on; }
void ctl_set_battery_lights(bool on) { battery_lights = on; }
void ctl_set_sticks(bool on) { sticks = on; }
bool ctl_has_sticks(void) { return sticks; }

static const char *home_does;      /* see ctl_set_home */
void ctl_set_home(const char *does) { home_does = does; }

static const char *const NAMES[CTL_PAGES] = {
	[CTL_FRONT]    = "On the front",
	[CTL_SIDES]    = "On the top and sides",
	[CTL_ANYWHERE] = "Anywhere",
	[CTL_MOVING]   = "Moving around",
	[CTL_SHELF]    = "On the shelves",
	[CTL_MENUS]    = "In menus",
	[CTL_GAME]     = "In a game",
	[CTL_STATES]   = "Save states, in a game",
	[CTL_GAMEMENU] = "In a game's menu",
	[CTL_PORTS]    = "In ports and PICO-8",
	[CTL_MUSE]     = "Now Playing",
	[CTL_MUSELIST] = "In Muse and Lore",
	[CTL_BOOK]     = "In an ebook",
};

const char *ctl_page_name(ctl_page p)
{
	return NAMES[(unsigned)p < CTL_PAGES ? p : CTL_FRONT];
}

/* "‹  On the shelf · 2 of 5  ›", the arrows only toward a page there is.
 * One buffer a page number deep, so two pagers built for a page and the
 * next are both still good. */
const char *ctl_pager(const char *name, int page, int pages)
{
	static char buf[4][64];
	static int k;
	char *b = buf[k = (k + 1) % 4];

	snprintf(b, sizeof buf[0], "%s%s · %d of %d%s",
	         page > 0 ? "\xe2\x80\xb9  " : "", name, page + 1, pages,
	         page + 1 < pages ? "  \xe2\x80\xba" : "");
	return b;
}

/* ChaOS: a console's controls (see controls.h). Its buttons that do
 * something, four to a page, then its shortcuts; each page under the row that
 * opens Button Mapping, so changing them is one press from reading them. */
#define CC_PER_PAGE 4

static int cc_buttons(const ctl_console *cc, int *idx)
{
	int n = 0, i;
	for (i = 0; i < CTL_CC_BUTTONS; i++)
		if (cc->value[i] && strcmp(cc->value[i], "None")) idx[n++] = i;
	return n;
}

/* What no mapping changes: MENU and its chords, and POWER */
static int cc_shortcuts(const ctl_console *cc, menu_row *out)
{
	int n = 0;
	out[n++] = (menu_row){ "MENU",        "Menu",              false };
	out[n++] = (menu_row){ "MENU+SELECT", "Save and quit",     false };
	out[n++] = (menu_row){ "F2",          "Fast forward",      false };
	if (cc->rewind)
		out[n++] = (menu_row){ "F1",      "Rewind, held",      false };
	/* the mini player; the Pixel 2 has no F1 */
	if (!fn_volume)
		out[n++] = (menu_row){ "MENU+F1", "Muse or Lore",      false };
	out[n++] = (menu_row){ "MENU+X",      "Screenshot",        false };
	/* ChaOS: the state chords (2.8.5-test), to and from the slot the in-game
	 * menu's Save and Load show */
	out[n++] = (menu_row){ "MENU+R1",     "Save state",        false };
	out[n++] = (menu_row){ "MENU+L1",     "Load state",        false };
	out[n++] = (menu_row){ "MENU+Left/Right", "State slot",    false };
	out[n++] = (menu_row){ "POWER",       "Save and turn off", false };
	return n;
}

int ctl_console_pages(const ctl_console *cc)
{
	int idx[CTL_CC_BUTTONS], nb = cc_buttons(cc, idx);
	menu_row sc[12];
	int ns = cc_shortcuts(cc, sc);
	return (nb + CC_PER_PAGE - 1) / CC_PER_PAGE + (ns + CC_PER_PAGE - 1) / CC_PER_PAGE;
}

int ctl_console_rows(const ctl_console *cc, int page, menu_row *out)
{
	int idx[CTL_CC_BUTTONS], nb = cc_buttons(cc, idx);
	int bpages = (nb + CC_PER_PAGE - 1) / CC_PER_PAGE;
	int pages = ctl_console_pages(cc), n = 0, i;
	menu_row sc[12];
	int ns = cc_shortcuts(cc, sc);
	const char *name;

	if (page < 0) page = 0;
	if (page >= pages) page = pages - 1;
	out[n] = (menu_row){ "Button Mapping", NULL, true };
	out[n++].opens = true;
	out[n++] = MENU_RULE;
	if (page < bpages) {
		for (i = page * CC_PER_PAGE; i < nb && i < (page + 1) * CC_PER_PAGE; i++)
			out[n++] = (menu_row){ cc->button[idx[i]], cc->value[idx[i]], false };
		name = "Buttons";
	} else {
		/* shared out evenly over their pages: 3 and 2 rather than 4 and 1 */
		int sp = page - bpages, spages = pages - bpages;
		int per = (ns + spages - 1) / spages;
		for (i = sp * per; i < ns && i < (sp + 1) * per; i++)
			out[n++] = sc[i];
		name = "Shortcuts";
	}
	out[n++] = MENU_RULE;
	out[n++] = MENU_NOTE(ctl_pager(name, page, pages));
	return n;
}

/* ChaOS: the Ports shelf's Controls. A port reads the buttons itself, as its
 * porter laid them out (most can be changed in the game's own settings);
 * ChaOS keeps only these. No Button Mapping row: nothing of it reaches a
 * port, and the console pages said MENU+SELECT saved and F2 fast forwarded,
 * which no port does (Aquilus, 2026-11-26). */
int ctl_ports_rows(menu_row *out)
{
	int n = 0;

	out[n++] = (menu_row){ "SELECT+START", "Quit the port", false };
	out[n++] = (menu_row){ "POWER",        "Resume, close or turn off", false };
	out[n++] = (menu_row){ "Other buttons", "The port's own", false };
	out[n++] = MENU_RULE;
	out[n++] = MENU_NOTE("Most ports let you change them in their own settings");
	return n;
}

/* The names a console goes by in a heading: the shelf's own where it is
 * short, the everyday short form where it is not */
const char *ctl_console_short(const char *tag, const char *name)
{
	static const char *const SHORT[][2] = {
		{ "GB", "GB" }, { "GBC", "GBC" }, { "GBA", "GBA" }, { "NES", "NES" },
		{ "SFC", "SNES" }, { "MD", "Genesis" }, { "SMS", "SMS" }, { "GG", "GG" },
		{ "PCE", "TG-16" }, { "NGP", "NGP" }, { "NGPC", "NGPC" }, { "PS", "PS1" }, { "DC", "DC" },
	};
	size_t i;
	for (i = 0; tag && i < sizeof SHORT / sizeof SHORT[0]; i++)
		if (!strcmp(tag, SHORT[i][0])) return SHORT[i][1];
	return name ? name : "";
}

/* A PAIR OF BUTTONS IS WRITTEN "L1/R1", with no air around the slash. Eric's,
 * 2026-09-20: spaced out it reads as two separate things rather than one
 * control with two ends, and it is not how he writes them. "+" is together. */
#define ROW(b, does) out[n++] = (menu_row){ b, does, false }

/* ChaOS: which is which, before what they do. The Brick Pro's sticks are on its
 * front; the Pixel 2, which has none of this, is drawn no picture. */
static int front(menu_row *out)
{
	int n = 0;

	ROW("D-pad", "Moves you around");
	if (sticks) ROW("Sticks", "Pressed in: L3, R3");
	ROW("A/B", "Choose, and back");
	ROW("X/Y", "More you can do");
	if (!fn_volume) ROW("F1/F2", "Shortcuts");
	ROW("MENU", "Menus, and shortcuts");
	ROW("SELECT/START", "Music, and books");
	return n;
}

static int sides(menu_row *out)
{
	int n = 0;

	ROW("L1/R1", "The outer shoulders");
	ROW("L2/R2", "The inner shoulders");
	ROW("Volume", "Louder, and quieter");
	if (home_does) ROW("Home", home_does);
	if (!fn_volume) ROW("Mute switch", "Sound off");
	ROW("POWER", "Turn off");
	return n;
}

/* (the volume and the mute switch say theirs on the page before) */
static int anywhere(menu_row *out)
{
	int n = 0;

	ROW("SELECT/START", "Muse, and Lore");
	ROW("MENU", "Menu for this place");
	ROW(fn_volume ? "FN+Volume" : "MENU+Volume", "Brightness");
	if (!fn_volume) ROW("MENU+X", "Take a screenshot");
	if (battery_lights) ROW("L2+R2", "Battery level");
	if (home_does) ROW("Home", home_does);
	ROW("POWER", "Save and turn off");
	return n;
}

static int moving(ctl_dir dir, menu_row *out)
{
	int n = 0;

	/* Which axis does what is the whole of UI Direction. Cubic takes both -
	 * systems on one, games on the other. */
	if (dir == CTL_CUBIC) {
		ROW("Up/Down", "The next console");
		ROW("Left/Right", "The next game");
	} else if (dir == CTL_VERTICAL) {
		ROW("Up/Down", "Along the shelf");
		ROW("Left/Right", "The next shelf");
	} else {
		ROW("Left/Right", "Along the shelf");
		ROW("Up/Down", "The next shelf");
	}
	ROW("L1/R1", "A screenful");
	ROW("L2/R2", "To the next letter");      /* ChaOS: shown big as it goes */
	if (sticks) ROW("Left stick", "As the d-pad");
	return n;
}

static int shelf(ctl_dir dir, menu_row *out)
{
	int n = 0;

	ROW("A", dir == CTL_CUBIC ? "Start the game" : "Open, or play");
	/* On the cube there is nowhere to go back to - the cube IS the shelf - so
	 * B is the console's menu there instead. */
	ROW("B", dir == CTL_CUBIC ? "Console's menu" : "Back");
	ROW("X", "Game info, box art");
	ROW("Y", "Add to Favorites");
	ROW("MENU", dir == CTL_CUBIC ? "The main menu" : "Menu for the shelf");
	if (!fn_volume) ROW("F1 or F2", "Back to the consoles");
	return n;
}

static int menus(menu_row *out)
{
	int n = 0;

	ROW("Up/Down", "Move");
	ROW("A", "Choose, or open");
	ROW("Left/Right", "Change a setting");
	ROW("B", "Back one page");
	ROW("MENU", "Close the menu");
	/* Home: either one alone, out of every menu. The Pixel 2 has neither */
	if (!fn_volume) ROW("F1 or F2", "Back to the shelves");
	return n;
}

/* What no mapping changes, as a console's own page has it too (cc_shortcuts) */
static int game(menu_row *out)
{
	int n = 0;

	ROW("MENU", "The game's menu");
	ROW("MENU+SELECT", "Save and quit");
	if (!fn_volume) ROW("MENU+F1", "Mini player");
	ROW("F2", "Fast forward");
	ROW("F1", "Held: rewind, if on");
	ROW("POWER", "Save and turn off");
	return n;
}

static int states(menu_row *out)
{
	int n = 0;

	ROW("MENU+R1", "Save your place");
	ROW("MENU+L1", "Go back to it");
	ROW("MENU+Left/Right", "Pick the slot");
	return n;
}

static int gamemenu(menu_row *out)
{
	int n = 0;

	ROW(CTL_PEEK_NAME, "Held: see the game");
	ROW("B", "Back one page");
	ROW("MENU", "Back to the game");
	if (!fn_volume) ROW("F1 or F2", "Its first page");
	ROW("SELECT/START", "Muse, and Lore");
	return n;
}

/* A port reads the buttons itself; ChaOS keeps only these */
static int ports(menu_row *out)
{
	int n = 0;

	ROW("SELECT+START", "Held: quit");
	ROW("POWER", "Resume, close or off");
	ROW("B/A", "PICO-8's O and X");
	ROW("Y/X", "PICO-8's O, X again");
	return n;
}

static int muse(menu_row *out)
{
	int n = 0;

	ROW("A", "Play, or pause");
	ROW("L1/R1", "Last, or next track");
	ROW("Left/Right", "10 seconds, or more");
	ROW("Y", "Play mode, or speed");
	ROW("X", "Playlists");
	ROW("B", "The album's songs");
	ROW(fn_volume ? "FN+both Volume" : "F1+F2", "Held: lock the screen");
	return n;
}

static int muselist(menu_row *out)
{
	int n = 0;

	ROW("A", "Open, or play");
	ROW("X", "Playlists, artwork");
	ROW("L1/R1", "A screenful");
	ROW("L2/R2", "To the next letter");
	ROW("MENU", "Their settings");
	ROW("SELECT/START", "Close, or switch");
	if (!fn_volume) ROW("F1 or F2", "Their first page");
	return n;
}

/* A book to read in Lore (#110). X's value says what the bars show rather than
 * calling them bars. */
static int book(menu_row *out)
{
	int n = 0;

	ROW("A", "Autoread on, or off");
	ROW("Left/Right", "A page");
	ROW("Up/Down", "A line");
	ROW("L1/R1", "A chapter");
	ROW("X", "How much is left");
	ROW("Y", "Text and chapters");
	ROW("B", "Back to Lore");
	return n;
}
#undef ROW

int ctl_rows(ctl_page p, ctl_dir dir, menu_row *out)
{
	switch (p) {
	case CTL_SIDES:    return sides(out);
	case CTL_ANYWHERE: return anywhere(out);
	case CTL_MOVING:   return moving(dir, out);
	case CTL_SHELF:    return shelf(dir, out);
	case CTL_MENUS:    return menus(out);
	case CTL_GAME:     return game(out);
	case CTL_STATES:   return states(out);
	case CTL_GAMEMENU: return gamemenu(out);
	case CTL_PORTS:    return ports(out);
	case CTL_MUSE:     return muse(out);
	case CTL_MUSELIST: return muselist(out);
	case CTL_BOOK:     return book(out);
	default:           return front(out);
	}
}

unsigned ctl_lit(const char *label)
{
#define B(x) (1u << (x))
	static const struct { const char *word; unsigned b; } WORDS[] = {
		{ "D-pad", B(HWT_UP) | B(HWT_DOWN) | B(HWT_LEFT) | B(HWT_RIGHT) },
		{ "Left stick", B(HWT_L3) }, { "Sticks", B(HWT_L3) | B(HWT_R3) },
		{ "Up", B(HWT_UP) }, { "Down", B(HWT_DOWN) }, { "Left", B(HWT_LEFT) }, { "Right", B(HWT_RIGHT) },
		{ "A", B(HWT_A) }, { "B", B(HWT_B) }, { "X", B(HWT_X) }, { "Y", B(HWT_Y) },
		{ "L1", B(HWT_L1) }, { "R1", B(HWT_R1) }, { "L2", B(HWT_L2) }, { "R2", B(HWT_R2) },
		{ "F1", B(HWT_F1) }, { "F2", B(HWT_F2) }, { "MENU", B(HWT_MENU) }, { "FN", B(HWT_MENU) },
		{ "SELECT", B(HWT_SELECT) }, { "START", B(HWT_START) },
		{ "Volume", B(HWT_VOLUP) | B(HWT_VOLDN) }, { "both Volume", B(HWT_VOLUP) | B(HWT_VOLDN) },
		{ "Mute switch", B(CTL_MUTE_BIT) }, { "POWER", B(HWT_POWER) }, { "Home", B(HWT_HOME) },
	};
#undef B
	unsigned lit = 0;

	while (label && *label) {
		const char *or = strstr(label, " or ");
		size_t w = strcspn(label, "/+"), i;

		if (or && (size_t)(or - label) < w) w = (size_t)(or - label);
		for (i = 0; i < sizeof WORDS / sizeof *WORDS; i++)
			if (strlen(WORDS[i].word) == w && !strncmp(WORDS[i].word, label, w)) break;
		if (i == sizeof WORDS / sizeof *WORDS) return 0;      /* a name of no button */
		lit |= WORDS[i].b;
		label += w;
		if (!strncmp(label, " or ", 4)) label += 4;
		else if (*label) label++;
	}
	return lit;
}
