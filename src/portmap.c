/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: Button Mapping for ports (portmap.h says what and why) */
#include "portmap.h"
#include "portkeys.h"

#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

/* ---- the keyboard -------------------------------------------------------- */

/* Names both mappers know (gptokeyb's util.cpp, gptokeyb2's keys.c) */
static const pm_keycap KEYS[] = {
	{ "esc", "Esc", "Esc", 0, 5 },
	{ "f1", "F1", "F1", 0, 4 }, { "f2", "F2", "F2", 0, 4 }, { "f3", "F3", "F3", 0, 4 },
	{ "f4", "F4", "F4", 0, 4 }, { "f5", "F5", "F5", 0, 4 }, { "f6", "F6", "F6", 0, 4 },
	{ "f7", "F7", "F7", 0, 4 }, { "f8", "F8", "F8", 0, 4 }, { "f9", "F9", "F9", 0, 4 },
	{ "f10", "F10", "F10", 0, 4 }, { "f11", "F11", "F11", 0, 4 }, { "f12", "F12", "F12", 0, 4 },

	{ "`", "`", "`", 1, 5 },
	{ "1", "1", "1", 1, 4 }, { "2", "2", "2", 1, 4 }, { "3", "3", "3", 1, 4 }, { "4", "4", "4", 1, 4 },
	{ "5", "5", "5", 1, 4 }, { "6", "6", "6", 1, 4 }, { "7", "7", "7", 1, 4 }, { "8", "8", "8", 1, 4 },
	{ "9", "9", "9", 1, 4 }, { "0", "0", "0", 1, 4 }, { "-", "-", "-", 1, 4 }, { "=", "=", "=", 1, 4 },

	{ "tab", "Tab", "Tab", 2, 5 },
	{ "q", "Q", "Q", 2, 4 }, { "w", "W", "W", 2, 4 }, { "e", "E", "E", 2, 4 }, { "r", "R", "R", 2, 4 },
	{ "t", "T", "T", 2, 4 }, { "y", "Y", "Y", 2, 4 }, { "u", "U", "U", 2, 4 }, { "i", "I", "I", 2, 4 },
	{ "o", "O", "O", 2, 4 }, { "p", "P", "P", 2, 4 }, { "[", "[", "[", 2, 4 }, { "]", "]", "]", 2, 4 },

	{ "capslock", "Caps", "Caps Lock", 3, 6 },
	{ "a", "A", "A", 3, 4 }, { "s", "S", "S", 3, 4 }, { "d", "D", "D", 3, 4 }, { "f", "F", "F", 3, 4 },
	{ "g", "G", "G", 3, 4 }, { "h", "H", "H", 3, 4 }, { "j", "J", "J", 3, 4 }, { "k", "K", "K", 3, 4 },
	{ "l", "L", "L", 3, 4 }, { ";", ";", ";", 3, 4 }, { "'", "'", "'", 3, 4 }, { "\\", "\\", "\\", 3, 3 },

	{ "leftshift", "Shift", "Left Shift", 4, 6 },
	{ "z", "Z", "Z", 4, 4 }, { "x", "X", "X", 4, 4 }, { "c", "C", "C", 4, 4 }, { "v", "V", "V", 4, 4 },
	{ "b", "B", "B", 4, 4 }, { "n", "N", "N", 4, 4 }, { "m", "M", "M", 4, 4 }, { ",", ",", ",", 4, 4 },
	{ ".", ".", ".", 4, 4 }, { "/", "/", "/", 4, 4 }, { "rightshift", "RShift", "Right Shift", 4, 7 },

	{ "leftctrl", "Ctrl", "Left Ctrl", 5, 6 }, { "leftalt", "Alt", "Left Alt", 5, 6 },
	{ "space", "Space", "Space", 5, 13 }, { "enter", "Enter", "Enter", 5, 8 },
	{ "backspace", "Back", "Backspace", 5, 7 },
	{ "rightalt", "RAlt", "Right Alt", 5, 6 }, { "rightctrl", "RCtrl", "Right Ctrl", 5, 7 },

	{ "up", "Up", "Up", 6, 4 }, { "down", "Down", "Down", 6, 6 },
	{ "left", "Left", "Left", 6, 5 }, { "right", "Right", "Right", 6, 6 },
	{ "home", "Home", "Home", 6, 6 }, { "end", "End", "End", 6, 5 },
	{ "pageup", "PgUp", "Page Up", 6, 6 }, { "pagedown", "PgDn", "Page Down", 6, 6 },
	{ "insert", "Ins", "Insert", 6, 4 }, { "delete", "Del", "Delete", 6, 5 },

	{ "numpad0", "0", "Keypad 0", 7, 3 }, { "numpad1", "1", "Keypad 1", 7, 3 },
	{ "numpad2", "2", "Keypad 2", 7, 3 }, { "numpad3", "3", "Keypad 3", 7, 3 },
	{ "numpad4", "4", "Keypad 4", 7, 3 }, { "numpad5", "5", "Keypad 5", 7, 3 },
	{ "numpad6", "6", "Keypad 6", 7, 3 }, { "numpad7", "7", "Keypad 7", 7, 3 },
	{ "numpad8", "8", "Keypad 8", 7, 3 }, { "numpad9", "9", "Keypad 9", 7, 3 },
	{ "numpad+", "+", "Keypad +", 7, 3 }, { "numpad-", "-", "Keypad -", 7, 3 },
	{ "numpad*", "*", "Keypad *", 7, 3 }, { "numpad/", "/", "Keypad /", 7, 3 },
	{ "numpad.", ".", "Keypad .", 7, 3 }, { "numpadenter", "Enter", "Keypad Enter", 7, 8 },

	{ "mouse_left", "L Click", "Left Click", 8, 9 }, { "mouse_right", "R Click", "Right Click", 8, 10 },
};
#define NKEYS ((int)(sizeof KEYS / sizeof KEYS[0]))
/* the last row's other two, "Default" and "Nothing", after its keys */
#define END_UNITS 17

int pm_keys(void) { return NKEYS; }
const pm_keycap *pm_key(int k) { return k >= 0 && k < NKEYS ? &KEYS[k] : NULL; }

int pm_key_find(const char *name)
{
	/* a key's other names, in the lists ports come with */
	static const char *const ALSO[][2] = {
		{ "shift", "leftshift" }, { "ctrl", "leftctrl" }, { "alt", "leftalt" }, { "escape", "esc" },
		{ "left_shift", "leftshift" }, { "right_shift", "rightshift" }, { "left_ctrl", "leftctrl" },
		{ "right_ctrl", "rightctrl" }, { "left_alt", "leftalt" }, { "right_alt", "rightalt" },
		{ "page_up", "pageup" }, { "page_down", "pagedown" },
		/* a sign on top of a key is that key to both of them */
		{ "~", "`" }, { "!", "1" }, { "@", "2" }, { "#", "3" }, { "$", "4" }, { "%", "5" }, { "^", "6" },
		{ "&", "7" }, { "*", "8" }, { "(", "9" }, { ")", "0" }, { "_", "-" }, { "+", "=" }, { "{", "[" },
		{ "}", "]" }, { ":", ";" }, { "\"", "'" }, { "|", "\\" }, { "<", "," }, { ">", "." }, { "?", "/" },
	};
	size_t i;

	for (i = 0; i < sizeof ALSO / sizeof ALSO[0]; i++)
		if (!strcasecmp(name, ALSO[i][0])) { name = ALSO[i][1]; break; }
	for (i = 0; i < (size_t)NKEYS; i++) if (!strcasecmp(name, KEYS[i].name)) return (int)i;
	return -1;
}

void pm_key_at(int k, int *row, int *x, int *units, int *row_units)
{
	int r = k >= 0 && k < NKEYS ? KEYS[k].row : PM_KEY_ROWS - 1, i, at = 0;

	*x = 0;
	*units = END_UNITS;
	for (i = 0; i < NKEYS; i++) {
		if (KEYS[i].row != r) continue;
		if (i == k) { *x = at; *units = KEYS[i].units; }
		at += KEYS[i].units;
	}
	if (r == PM_KEY_ROWS - 1) {
		if (k == PK_OWN) *x = at;
		else if (k < 0) *x = at + END_UNITS;
		at += 2 * END_UNITS;
	}
	*row = r;
	*row_units = at;
}

/* The key of row r whose middle is nearest `mid` (a share of the row's width,
 * in thousandths) */
static int nearest(int r, int mid)
{
	static const int END[] = { PK_OWN, PK_NOTHING };
	int best = PK_OWN, d = 1 << 20, i;

	for (i = 0; i < NKEYS + 2; i++) {
		int k = i < NKEYS ? i : END[i - NKEYS], row, x, u, w, m;

		pm_key_at(k, &row, &x, &u, &w);
		if (row != r) continue;
		m = (2 * x + u) * 500 / w - mid;
		if (m < 0) m = -m;
		if (m < d) { d = m; best = k; }
	}
	return best;
}

int pm_key_step(int k, int dx, int dy)
{
	int row, x, u, w;

	if (k >= NKEYS || k < PK_NOTHING) k = PK_OWN;
	pm_key_at(k, &row, &x, &u, &w);
	if (dy) return nearest((row + dy + PM_KEY_ROWS) % PM_KEY_ROWS, (2 * x + u) * 500 / w);
	if (dx) {
		int list[32], n = 0, at = 0, i;

		for (i = 0; i < NKEYS; i++) if (KEYS[i].row == row) { if (i == k) at = n; list[n++] = i; }
		if (row == PM_KEY_ROWS - 1) {
			if (k == PK_OWN) at = n;
			list[n++] = PK_OWN;
			if (k == PK_NOTHING) at = n;
			list[n++] = PK_NOTHING;
		}
		return list[(at + dx + n) % n];
	}
	return k;
}

/* ---- the buttons ---------------------------------------------------------- */

/* The mapper's names in the order of the slots, laid out as an Xbox pad is:
 * its a is the Brick's B. Nintendo: a is A (run.sh's CHAOS_PAD) */
static const char *gptk_name(int slot, bool nintendo)
{
	static const char *const N[PM_SLOTS] = {
		"b", "a", "y", "x", "l1", "r1", "l2", "r2", "l3", "r3", "back", "start",
		"up", "down", "left", "right",
		"left_analog_up", "left_analog_down", "left_analog_left", "left_analog_right",
		"right_analog_up", "right_analog_down", "right_analog_left", "right_analog_right"
	};
	static const char *const F[4] = { "a", "b", "x", "y" };

	return nintendo && slot < 4 ? F[slot] : N[slot];
}

const char *pm_slot_name(int slot)
{
	static const char *const N[PM_SLOTS] = {
		"A", "B", "X", "Y", "L1", "R1", "L2", "R2", "L3", "R3", "SELECT", "START",
		"D-Pad Up", "D-Pad Down", "D-Pad Left", "D-Pad Right",
		"Left Stick Up", "Left Stick Down", "Left Stick Left", "Left Stick Right",
		"Right Stick Up", "Right Stick Down", "Right Stick Left", "Right Stick Right"
	};
	return slot >= 0 && slot < PM_SLOTS ? N[slot] : "";
}

const char *pm_group_name(int slot)
{
	return PM_GROUP(slot) == PM_DPAD ? "D-Pad" : PM_GROUP(slot) == PM_LSTICK ? "Left Stick" : "Right Stick";
}

/* ---- the port's own list -------------------------------------------------- */

#define VARS 96
#define VALS 4
#define OPTS 16
typedef struct { char name[40], val[VALS][240]; int n; } sh_var;
typedef struct { sh_var v[VARS]; int n; } sh_vars;

static sh_var *var_of(sh_vars *s, const char *name, size_t l)
{
	int i;

	for (i = 0; i < s->n; i++)
		if (strlen(s->v[i].name) == l && !strncmp(s->v[i].name, name, l)) return &s->v[i];
	return NULL;
}

static void var_add(sh_vars *s, const char *name, size_t l, const char *val)
{
	sh_var *v = var_of(s, name, l);
	int i;

	if (!v) {
		if (s->n == VARS || l >= sizeof s->v[0].name) return;
		v = &s->v[s->n++];
		memset(v, 0, sizeof *v);
		memcpy(v->name, name, l);
	}
	for (i = 0; i < v->n; i++) if (!strcmp(v->val[i], val)) return;
	/* more ways than are kept: not one of them is told */
	if (v->n == VALS || strlen(val) >= sizeof v->val[0]) { v->n = VALS; snprintf(v->val[0], sizeof v->val[0], "$("); return; }
	snprintf(v->val[v->n++], sizeof v->val[0], "%s", val);
}

/* One word of the shell at p, its quotes gone, its variables left */
static const char *word(const char *p, char *out, size_t n)
{
	size_t k = 0;
	char q = 0;

	for (; *p && *p != '\n' && *p != '\r'; p++) {
		if (q ? *p == q : *p == '"' || *p == '\'') { q = q ? 0 : *p; continue; }
		if (!q && strchr(" \t;&|", *p)) break;
		if (k + 1 < n) out[k++] = *p;
	}
	out[k] = '\0';
	return p;
}

static bool name_ch(char c)
{
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}

/* Every way `s` can come out, into opt; a part only a shell could work out
 * leaves that way out */
static void expand(sh_vars *v, const char *s, const char *done, int deep, char opt[][512], int *n)
{
	char out[512];
	size_t k = strlen(done);

	if (deep > 8 || k >= sizeof out) return;
	memcpy(out, done, k + 1);
	for (; *s; s++) {
		if (*s == '`') return;
		if (*s == '$') {
			const char *a = s + 1, *e;
			bool brace = *a == '{';
			sh_var *x;
			int i;

			if (brace) a++;
			for (e = a; name_ch(*e); e++) ;
			if (e == a || (brace && *e != '}') || !(x = var_of(v, a, (size_t)(e - a)))) return;
			for (i = 0; i < x->n; i++) {
				char rest[1024];

				if (snprintf(rest, sizeof rest, "%s%s", x->val[i], e + (brace ? 1 : 0)) >= (int)sizeof rest) return;
				expand(v, rest, out, deep + 1, opt, n);
			}
			return;
		}
		if (k + 1 >= sizeof out) return;
		out[k++] = *s;
		out[k] = '\0';
	}
	if (*n < OPTS) snprintf(opt[(*n)++], 512, "%s", out);
}

/* A path of the port's as the card has it: everything is under the Ports
 * folder, whatever the script calls where it is */
static bool on_card(const char *p, const char *ports, char *out, size_t n)
{
	const char *q = strstr(p, "/ports/");

	if (!q || strstr(q, "..")) return false;
	return snprintf(out, n, "%s/%s", ports, q + 7) < (int)n;
}

int pm_list_path(const char *script, const char *ports, int sticks, char *out, size_t n, bool *two)
{
	static sh_vars v;
	static char ask[OPTS][512], dir[OPTS][512], opt[OPTS][512];
	char *line = NULL, w[512], num[4];
	size_t room = 0;
	int asks = 0, dirs = 0, opts = 0, i, j;
	bool found = false, one = false;
	FILE *f = fopen(script, "r");

	*two = false;
	if (!f) return PL_UNKNOWN;
	memset(&v, 0, sizeof v);
	snprintf(num, sizeof num, "%d", sticks);
	var_add(&v, "directory", 9, "roms");
	var_add(&v, "ANALOG_STICKS", 13, num);
	var_add(&v, "ANALOGSTICKS", 12, num);
	var_add(&v, "DEVICE_ARCH", 11, "aarch64");
	var_add(&v, "CFW_NAME", 8, "ChaOS");
	var_add(&v, "DISPLAY_WIDTH", 13, "1024");
	var_add(&v, "DISPLAY_HEIGHT", 14, "768");
	while (getline(&line, &room, f) >= 0) {
		const char *p = line + strspn(line, " \t"), *e, *g;

		if (*p == '#') continue;
		portkeys_uncomment(line);
		if (!strncmp(p, "export ", 7)) p += 7 + strspn(p + 7, " \t");
		for (e = p; name_ch(*e); e++) ;
		if (e > p && *e == '=') {
			word(e + 1, w, sizeof w);
			var_add(&v, p, (size_t)(e - p), w);
			if ((size_t)(e - p) != 7 || strncmp(p, "GAMEDIR", 7)) goto keys;
		} else if (!strncmp(p, "cd ", 3)) {
			word(p + 3 + strspn(p + 3, " \t"), w, sizeof w);
		} else goto keys;
		if (dirs < OPTS && strlen(w) < sizeof dir[0]) memcpy(dir[dirs++], w, strlen(w) + 1);
keys:
		if (!(g = strstr(p, "$GPTOKEYB")) && !(g = strstr(p, "${GPTOKEYB"))) continue;
		if (!(e = strstr(g, " -c"))) continue;
		e += 3 + strspn(e + 3, " \t");
		word(e, w, sizeof w);
		*(strstr(g, "GPTOKEYB2") ? two : &one) = true;
		if (asks < OPTS) snprintf(ask[asks++], sizeof ask[0], "%s", w);
	}
	free(line);
	fclose(f);
	if (one && *two) return PL_MANY;
	for (i = 1; i < asks; i++) if (strcmp(ask[i], ask[0])) return PL_MANY;
	for (i = 0; i < asks; i++) {
		opts = 0;
		expand(&v, ask[i], "", 0, opt, &opts);
		for (j = 0; j < opts; j++) {
			static char at[OPTS][512];
			int ats = 0, d;

			if (opt[j][0] == '/') at[ats++][0] = '\0';   /* needs no folder before it */
			else for (d = 0; d < dirs; d++) expand(&v, dir[d], "", 0, at, &ats);
			for (d = 0; d < ats; d++) {
				char full[1100], card[1100];
				const char *o = opt[j];

				while (!strncmp(o, "./", 2)) o += 2;
				if (opt[j][0] == '/') {
					if (snprintf(full, sizeof full, "%s", o) >= (int)sizeof full) continue;
				} else {
					size_t l = strlen(at[d]);

					while (l && at[d][l - 1] == '/') at[d][--l] = '\0';
					if (snprintf(full, sizeof full, "%s/%s", at[d], o) >= (int)sizeof full) continue;
				}
				if (!on_card(full, ports, card, sizeof card) || access(card, R_OK) != 0) continue;
				if (found && strcmp(out, card)) return PL_UNKNOWN;   /* one of two: not told */
				if (strlen(card) >= n) return PL_UNKNOWN;
				snprintf(out, n, "%s", card);
				found = true;
			}
		}
	}
	return found ? PL_ONE : PL_UNKNOWN;
}

static int slot_of(const char *name, bool two, bool nintendo)
{
	int i;

	if (two && !strcasecmp(name, "select")) name = "back";
	for (i = 0; i < PM_SLOTS; i++) if (!strcasecmp(name, gptk_name(i, nintendo))) return i;
	return -1;
}

static int group_of(const char *name)
{
	return !strcasecmp(name, "dpad") ? PM_DPAD : !strcasecmp(name, "left_analog") ? PM_LSTICK :
	       !strcasecmp(name, "right_analog") ? PM_RSTICK : -1;
}

/* Says what a slot sends, by one word of the list */
static void own_word(pm_own *o, int s, const char *w, bool two)
{
	const char *mod = !strcasecmp(w, "add_shift") ? "Shift+" : !strcasecmp(w, "add_ctrl") ? "Ctrl+" :
	                  !strcasecmp(w, "add_alt") ? "Alt+" : NULL;
	const char *c;
	int k;

	if (mod) { snprintf(o->mod[s], sizeof o->mod[s], "%s", mod); return; }
	if (!strcasecmp(w, "repeat")) return;
	if (!strncasecmp(w, "mouse_movement", 14) && PM_IS_DIR(s)) {
		/* the old mapper by the word on "up" alone */
		if (two || s == PM_GROUP(s)) for (k = 0; k < 4; k++) o->key[PM_GROUP(s) + k] = PK_MOUSE;
		return;
	}
	/* the old mapper wants a key's name as it writes it, and has one for each */
	k = pm_key_find(w);
	if (k >= 0 && !two && (strcmp(w, "escape") == 0 || (strchr(w, '_') && w[1] && strncmp(w, "mouse_", 6)))) k = -1;
	for (c = w; !two && *c; c++) if (*c >= 'A' && *c <= 'Z') k = -1;
	if (k >= 0) o->key[s] = k;
	/* the new one passes over a word it doesn't know, the pointer kept */
	else if (two && o->key[s] == PK_MOUSE && strcasecmp(w, "clear")) return;
	else {
		/* what a list has for nothing: \", or any word without a letter */
		for (c = w; *c && !name_ch(*c); c++) ;
		o->key[s] = !*c || !strcasecmp(w, "clear") ? PK_NOTHING : PK_OTHER;
	}
}

/* The old mapper reads "button = key" as words, over the ends of lines: a
 * button with nothing after its = takes the next line's word, and one with no
 * space before its = isn't seen (its config.cpp) */
static void own_old(pm_own *o, FILE *f, bool nintendo, bool mouse[3])
{
	char b[256], w[256];
	int c, s;

	for (;;) {
		b[0] = '\0';
		if (fscanf(f, "%255s", b) != 1) return;
		while ((c = fgetc(f)) == ' ' || c == '\t' || c == '\n' || c == '\r') ;
		if (c != '=') {
			if (c == EOF) return;
			ungetc(c, f);
			if (b[0] == '#') while ((c = fgetc(f)) != '\n' && c != EOF) ;
			continue;
		}
		if (fscanf(f, "%255s", w) != 1) return;
		if ((s = slot_of(b, false, nintendo)) < 0 || strcmp(b, gptk_name(s, nintendo))) continue;
		own_word(o, s, w, false);
		if (PM_IS_DIR(s) && s == PM_GROUP(s) && !strcmp(w, "mouse_movement_up")) mouse[(s - PM_DPAD) / 4] = true;
	}
}

void pm_own_read(const char *path, bool two, bool nintendo, pm_own *o)
{
	/* the old mapper's own, for a button its list leaves out (structs.h) */
	static const char *const LEFT[][2] = {
		{ "a", "x" }, { "b", "z" }, { "x", "c" }, { "y", "a" }, { "l1", "rightshift" }, { "l2", "home" },
		{ "r1", "leftshift" }, { "r2", "end" }, { "l3", "mouse_left" }, { "r3", "mouse_right" },
		{ "back", "esc" }, { "start", "enter" }, { "up", "up" }, { "down", "down" }, { "left", "left" },
		{ "right", "right" }, { "left_analog_up", "w" }, { "left_analog_down", "s" },
		{ "left_analog_left", "a" }, { "left_analog_right", "d" }, { "right_analog_up", "end" },
		{ "right_analog_down", "home" }, { "right_analog_left", "left" }, { "right_analog_right", "right" },
	};
	FILE *f = path ? fopen(path, "r") : NULL;
	char *line = NULL;
	size_t room = 0, i;
	int s;
	bool ours = true, mouse[3] = { false };

	memset(o, 0, sizeof *o);
	for (s = 0; s < PM_SLOTS; s++) o->key[s] = !f ? PK_UNKNOWN : PK_NOTHING;
	if (!f) return;
	if (!two) for (i = 0; i < sizeof LEFT / sizeof LEFT[0]; i++)
		o->key[slot_of(LEFT[i][0], false, nintendo)] = pm_key_find(LEFT[i][1]);
	if (!two) {
		own_old(o, f, nintendo, mouse);
	} else while (getline(&line, &room, f) >= 0) {
		char *p = line + strspn(line, " \t\xEF\xBB\xBF"), *e, *t, *save = NULL;
		int g;

		p[strcspn(p, "\r\n")] = '\0';
		if (*p == '#' || *p == ';' || !*p) continue;
		if (*p == '[') { ours = !strncasecmp(p, "[controls]", 10); continue; }
		if (!ours || !(e = strchr(p, '='))) continue;
		*e++ = '\0';
		p[strcspn(p, " \t")] = '\0';
		s = slot_of(p, true, nintendo);
		g = group_of(p);
		if (s < 0 && g < 0) continue;
		if (s >= 0) o->mod[s][0] = '\0';
		for (t = strtok_r(e, " \t", &save); t; t = strtok_r(NULL, " \t", &save)) {
			char w[64];
			size_t l;

			if (*t == '#' || *t == ';') break;
			snprintf(w, sizeof w, "%s", t);
			l = strlen(w);
			/* the new one's words may be in quotes */
			if (l > 2 && (w[0] == '"' || w[0] == '\'') && w[l - 1] == w[0]) {
				memmove(w, w + 1, l - 2);
				w[l - 2] = '\0';
			}
			if (g >= 0) {
				int k;
				static const char *const AR[] = { "up", "down", "left", "right" };

				for (k = 0; k < 4; k++)
					own_word(o, g + k, !strcasecmp(w, "arrow_keys") ? AR[k] : w, true);
			} else own_word(o, s, w, true);
		}
	}
	free(line);
	fclose(f);
	/* the pointer, once asked for, keeps all four, whatever else they say */
	for (s = 0; s < 12; s++) if (mouse[s / 4]) o->key[PM_DPAD + s] = PK_MOUSE;
	for (s = 0; s < PM_SLOTS; s++) if (o->key[s] < 0) o->mod[s][0] = '\0';
}

/* ---- what the player chose ------------------------------------------------ */

static const char *const SPEC[PM_SLOTS] = {
	"A", "B", "X", "Y", "L1", "R1", "L2", "R2", "L3", "R3", "SELECT", "START",
	"DU", "DD", "DL", "DR", "LU", "LD", "LL", "LR", "RU", "RD", "RL", "RR"
};

void pm_from_spec(const char *spec, pm_map *m)
{
	int i;

	for (i = 0; i < PM_SLOTS; i++) m->key[i] = PK_OWN;
	while (spec && *spec) {
		size_t l = strcspn(spec, " ");
		char w[48];
		char *c;

		snprintf(w, sizeof w, "%.*s", (int)l, spec);
		spec += l + strspn(spec + l, " ");
		if (!(c = strchr(w, ':'))) continue;
		*c++ = '\0';
		for (i = 0; i < PM_SLOTS; i++) {
			if (strcmp(w, SPEC[i])) continue;
			m->key[i] = !strcmp(c, "none") ? PK_NOTHING :
			            !strcmp(c, "mouse") && PM_IS_DIR(i) ? PK_MOUSE : pm_key_find(c);   /* -1, not known: its own */
		}
	}
	/* the pointer is all four's or none's */
	for (i = PM_DPAD; i < PM_SLOTS; i++)
		if (m->key[i] == PK_MOUSE && pm_set_of(m, PM_GROUP(i)) != PS_MOUSE) m->key[i] = PK_OWN;
}

void pm_to_spec(const pm_map *m, char *out, size_t n)
{
	size_t k = 0;
	int i;

	out[0] = '\0';
	for (i = 0; i < PM_SLOTS; i++) {
		int w;

		if (m->key[i] == PK_OWN) continue;
		w = snprintf(out + k, n - k, "%s%s:%s", k ? " " : "", SPEC[i],
		             m->key[i] == PK_MOUSE ? "mouse" : pm_key(m->key[i]) ? pm_key(m->key[i])->name : "none");
		if (w < 0 || (size_t)w >= n - k) { out[k] = '\0'; return; }
		k += (size_t)w;
	}
}

bool pm_changed(const pm_map *m)
{
	int i;

	for (i = 0; i < PM_SLOTS; i++) if (m->key[i] != PK_OWN) return true;
	return false;
}

int pm_now(const pm_map *m, const pm_own *o, int s)
{
	return m->key[s] != PK_OWN ? m->key[s] : o->key[s];
}

static const char *say(int k, const char *mod, char *buf, size_t n)
{
	snprintf(buf, n, "%s%s", k >= 0 ? mod : "",
	         pm_key(k) ? pm_key(k)->say : k == PK_NOTHING ? "Nothing" : k == PK_MOUSE ? "Mouse" :
	         k == PK_OTHER ? "Special" : "Default");
	return buf;
}

const char *pm_say(const pm_map *m, const pm_own *o, int s, char *buf, size_t n)
{
	return say(pm_now(m, o, s), m->key[s] == PK_OWN ? o->mod[s] : "", buf, n);
}

const char *pm_say_own(const pm_own *o, int s, char *buf, size_t n)
{
	return say(o->key[s], o->mod[s], buf, n);
}

int pm_same(const pm_map *m, const pm_own *o, int s)
{
	int k = pm_now(m, o, s), i;

	if (k < 0) return -1;
	for (i = 0; i < PM_SLOTS; i++)
		if (i != s && pm_now(m, o, i) == k &&
		    !strcmp(m->key[i] == PK_OWN ? o->mod[i] : "", m->key[s] == PK_OWN ? o->mod[s] : "")) return i;
	return -1;
}

void pm_set(pm_map *m, const pm_own *o, int s, int key)
{
	int g, i;

	if (s < 0 || s >= PM_SLOTS || key >= NKEYS || key < PK_NOTHING) return;
	if (PM_IS_DIR(s) && pm_now(m, o, s) == PK_MOUSE) {
		/* one direction off the pointer takes it off all four */
		g = PM_GROUP(s);
		for (i = g; i < g + 4; i++) m->key[i] = key == PK_OWN ? PK_OWN : PK_NOTHING;
		/* Default for one is Default for all four: the others were left
		 * with nothing (the separate review) */
		if (key == PK_OWN) return;
	} else if (PM_IS_DIR(s) && key == PK_OWN && o->key[s] == PK_MOUSE) {
		/* and back to the port's own takes all four back */
		g = PM_GROUP(s);
		for (i = g; i < g + 4; i++) m->key[i] = PK_OWN;
		return;
	}
	m->key[s] = key;
}

static const char *const SETS[PS_SETS][4] = {
	[PS_ARROWS] = { "up", "down", "left", "right" },
	[PS_WASD]   = { "w", "s", "a", "d" },
	[PS_KEYPAD] = { "numpad8", "numpad2", "numpad4", "numpad6" },
};

static int set_key(int set, int i)
{
	return set == PS_OWN ? PK_OWN : set == PS_MOUSE ? PK_MOUSE : set == PS_NOTHING ? PK_NOTHING :
	       pm_key_find(SETS[set][i]);
}

static int set_match(const int k[4])
{
	int s, i;

	for (s = PS_ARROWS; s < PS_SETS; s++) {
		for (i = 0; i < 4 && k[i] == set_key(s, i); i++) ;
		if (i == 4) return s;
	}
	return PS_MIXED;
}

int pm_set_of(const pm_map *m, int g)
{
	const int *k = m->key + g;

	if (k[0] == PK_OWN && k[1] == PK_OWN && k[2] == PK_OWN && k[3] == PK_OWN) return PS_OWN;
	return set_match(k);
}

void pm_set_group(pm_map *m, int g, int set)
{
	int i;

	if (set < 0 || set >= PS_SETS) return;
	for (i = 0; i < 4; i++) m->key[g + i] = set_key(set, i);
}

const char *pm_set_name(int set)
{
	static const char *const N[] = { "Default", "Arrows", "WASD", "Keypad", "Mouse", "Nothing", "Mixed" };
	return N[set >= 0 && set <= PS_MIXED ? set : PS_OWN];
}

const char *pm_say_group(const pm_map *m, const pm_own *o, int g, char *buf, size_t n)
{
	int k[4], i, s;

	for (i = 0; i < 4; i++) {
		k[i] = pm_now(m, o, g + i);
		if (k[i] == PK_UNKNOWN) { snprintf(buf, n, pm_set_of(m, g) == PS_OWN ? "Default" : "Changed"); return buf; }
	}
	s = set_match(k);
	if (s == PS_MIXED) {
		char w[4][24];

		for (i = 0; i < 4; i++) pm_say(m, o, g + i, w[i], sizeof w[i]);
		if (snprintf(buf, n, "%s, %s, %s, %s", w[0], w[1], w[2], w[3]) > 18) snprintf(buf, n, "Four keys");
	} else snprintf(buf, n, "%s", pm_set_name(s));
	return buf;
}

int pm_write(const pm_map *m, bool nintendo, FILE *f)
{
	int i, n = 0;

	for (i = 0; i < PM_SLOTS; i++) {
		if (m->key[i] == PK_OWN) continue;
		fprintf(f, "%s %s\n", gptk_name(i, nintendo),
		        m->key[i] == PK_MOUSE ? "mouse" : pm_key(m->key[i]) ? pm_key(m->key[i])->name : "clear");
		n++;
	}
	return n;
}

int pm_rows(bool sticks, bool keys, int *ids)
{
	int n = 0, i;

	if (!keys) {
		ids[n++] = PMR_FIX;
		ids[n++] = PMR_RULE;
		ids[n++] = PMR_MANY;
		return n;
	}
	for (i = 0; i < PM_DPAD; i++) if (sticks || (i != PM_L3 && i != PM_R3)) ids[n++] = i;
	ids[n++] = PM_DPAD;
	if (sticks) { ids[n++] = PM_LSTICK; ids[n++] = PM_RSTICK; }
	ids[n++] = PMR_RULE;
	ids[n++] = PMR_FIX;
	ids[n++] = PMR_RESET;
	return n;
}
