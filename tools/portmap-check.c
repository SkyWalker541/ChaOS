/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: make check-portmap. Button Mapping for ports (src/portmap.c): the
 * port's list found and read as its mapper reads it, each button's key set
 * alone, and the keyboard's every key reached. tools/portmap-check.sh then
 * starts a port with what this writes. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "../src/portmap.h"

static int bad;
static void ck(bool ok, const char *what) { if (!ok) { printf("FAIL %s\n", what); bad++; } }
static char dir[256];

static void put(const char *name, const char *text)
{
	char p[600];
	FILE *f;

	snprintf(p, sizeof p, "%s/%s", dir, name);
	if (!(f = fopen(p, "w"))) { perror(p); exit(1); }
	fputs(text, f);
	fclose(f);
}

static const char *own(const char *list, bool two, bool nintendo, int slot)
{
	static char buf[48];
	char p[600];
	pm_own o;

	put("list", list);
	snprintf(p, sizeof p, "%s/list", dir);
	pm_own_read(p, two, nintendo, &o);
	return pm_say_own(&o, slot, buf, sizeof buf);
}
#define OWN(l, two, nin, s, want) do { const char *g_ = own(l, two, nin, s); \
	if (strcmp(g_, want)) { printf("FAIL %s: [%s], not [%s]\n", #l " " #s, g_, want); bad++; } } while (0)

static void lists(void)
{
	/* Need For Speed II SE's own: an Xbox pad's a is the Brick's B */
	const char *nfs = "back = esc\nstart = enter\na = up\nb = down\nx = b\ny = space\nup = up\n"
	                  "right_analog_up = \\\"\n";
	OWN(nfs, false, false, PM_B, "Up"); OWN(nfs, false, false, PM_A, "Down");
	OWN(nfs, false, false, PM_Y, "B"); OWN(nfs, false, false, PM_X, "Space");
	OWN(nfs, false, true, PM_A, "Up"); OWN(nfs, false, true, PM_X, "B");
	OWN(nfs, false, false, PM_SELECT, "Esc"); OWN(nfs, false, false, PM_RSTICK, "Nothing");
	OWN(nfs, false, false, PM_L1, "Right Shift");           /* left out: the mapper's own */
	OWN(nfs, true, false, PM_L1, "Nothing");                /* and the new one has none */
	/* read as words by the old one: a blank takes the next line's */
	OWN("a =\nstart = esc\n", false, false, PM_START, "Enter");
	OWN("a=x\nb = q\n", false, false, PM_B, "X");           /* no space, not seen: its own x */
	OWN("a = ESC\n", false, false, PM_B, "Special");
	OWN("select = l\n", false, false, PM_SELECT, "Esc"); OWN("select = l\n", true, false, PM_SELECT, "L");
	OWN("# a = q\na = w\na = add_shift\na = repeat\n", false, false, PM_B, "Shift+W");
	OWN("left_analog_up = mouse_movement_up\nleft_analog_down = s\n", false, false, PM_LSTICK + 1, "Mouse");
	OWN("a = <\n", false, false, PM_B, ",");
	/* the new one's sections, quotes and comments */
	const char *ini = "[config]\ndeadzone = 2000\n[controls]\na = \"enter\" ; yes\nl2 = hold_state hotkey\n"
	                  "left_analog = mouse_movement\nright_analog = arrow_keys repeat\n[controls:hotkey]\na = q\n";
	OWN(ini, true, false, PM_B, "Enter"); OWN(ini, true, false, PM_L2, "Special");
	OWN(ini, true, false, PM_LSTICK + 3, "Mouse"); OWN(ini, true, false, PM_RSTICK + 2, "Left");
}

static void found(void)
{
	static const struct { const char *script, *want; bool two; } T[] = {
		{ "GAMEDIR=/$directory/ports/g\ncd $GAMEDIR\n$GPTOKEYB \"x\" -c \"./g.gptk\" &\n", "g/g.gptk", false },
		{ "GAMEDIR=\"/$directory/ports/g\"\nBINARY=g\n$GPTOKEYB2 \"$BINARY\" -c \"$GAMEDIR/${BINARY}.gptk\" &\n", "g/g.gptk", true },
		{ "GAMEDIR=/$directory/ports/g\n$GPTOKEYB x -c \"./g.gptk.$ANALOG_STICKS\" &\n", "g/g.gptk.2", false },
		/* could be either: not told */
		{ "GAMEDIR=/$directory/ports/g\nK=g.gptk\nK=g.gptk.2\n$GPTOKEYB x -c \"$K\" &\n", NULL, false },
		{ "GAMEDIR=/$directory/ports/g\nK=$(ls)\n$GPTOKEYB x -c \"$K\" &\n", NULL, false },
		{ "GAMEDIR=/$directory/ports/../../etc\n$GPTOKEYB x -c \"./passwd\" &\n", NULL, false },
		{ "GAMEDIR=/$directory/ports/g\n$GPTOKEYB x & #-c ./g.gptk\n", NULL, false },
		/* a launcher's and its game's: one set of keys can't serve both */
		{ "GAMEDIR=/$directory/ports/g\n$GPTOKEYB l -c ./l.gptk &\n$GPTOKEYB x -c ./g.gptk &\n", NULL, false },
	};
	char s[600], ports[600], out[900], want[900];
	bool two;
	size_t i;

	snprintf(ports, sizeof ports, "%s/Ports", dir); mkdir(ports, 0755);
	snprintf(s, sizeof s, "%s/Ports/g", dir); mkdir(s, 0755);
	put("Ports/g/g.gptk", "a = b\n"); put("Ports/g/g.gptk.2", "a = c\n");
	snprintf(s, sizeof s, "%s/s.sh", dir);
	for (i = 0; i < sizeof T / sizeof T[0]; i++) {
		put("s.sh", T[i].script);
		snprintf(want, sizeof want, "%s/%s", ports, T[i].want ? T[i].want : "");
		ck(pm_list_path(s, ports, 2, out, sizeof out, &two) == (T[i].want ? PL_ONE : i >= 7 ? PL_MANY : PL_UNKNOWN) &&
		   (!T[i].want || (!strcmp(out, want) && two == T[i].two)), T[i].script);
	}
}

/* Every row the screen can have, pressed: that button's key moves, no other */
static void rows(void)
{
	int ids[PMR_MAX], n, st, i, j;
	pm_map m, back;
	pm_own o;
	char spec[512];

	put("list", "a = a\ndown = down\nleft_analog_up = mouse_movement_up\n");
	{ char p[600]; snprintf(p, sizeof p, "%s/list", dir); pm_own_read(p, false, false, &o); }
	for (st = 0; st < 2; st++) {
		bool seen[PM_SLOTS] = { false };

		n = pm_rows(st, true, ids);
		ck(n <= PMR_MAX, "no more rows than there is room for");
		for (i = 0; i < n; i++) {
			if (ids[i] >= PM_SLOTS) continue;
			ck(!seen[ids[i]], "a button once"); seen[ids[i]] = true;
			for (int k = 0; k < (ids[i] >= PM_DPAD ? 4 : 1); k++) {
				int s = ids[i] + k;

				pm_from_spec("", &m);
				pm_set(&m, &o, s, pm_key_find("f5"));
				for (j = 0; j < PM_SLOTS; j++)
					ck(j == s ? m.key[j] == pm_key_find("f5") :
					   PM_IS_DIR(s) && o.key[s] == PK_MOUSE && PM_GROUP(j) == PM_GROUP(s) && PM_IS_DIR(j)
					   ? m.key[j] == PK_NOTHING : m.key[j] == PK_OWN, "a button's key moves alone");
				pm_to_spec(&m, spec, sizeof spec);
				pm_from_spec(spec, &back);
				ck(!memcmp(&m, &back, sizeof m), "kept and read back the same");
				pm_set(&m, &o, s, PK_OWN);
				if (o.key[s] != PK_MOUSE) ck(!pm_changed(&m), "and Default is as it was");
				else {
					/* all four of the pointer's go back together */
					for (j = 0; j < 4; j++) ck(m.key[PM_GROUP(s) + j] == PK_OWN, "the pointer back whole");
				}
			}
		}
		ck(seen[PM_L3] == st && seen[PM_LSTICK] == st && seen[PM_RSTICK] == st, "sticks only where there are any");
		ck(ids[n - 1] == PMR_RESET && ids[n - 2] == PMR_FIX, "the other two last");
	}
	ck(pm_rows(1, false, ids) == 3 && ids[0] == PMR_FIX, "a port with two lists: Fix Double Buttons alone");
	/* the player's own pointer, then Default for one: all four as they were
	 * (the separate review: the other three were left with nothing) */
	pm_from_spec("", &m);
	pm_set_group(&m, PM_DPAD, PS_MOUSE);
	pm_set(&m, &o, PM_DPAD, PK_OWN);
	ck(!pm_changed(&m), "Default for one of the pointer's is Default for all");
	/* every set, whole */
	for (i = PM_DPAD; i < PM_SLOTS; i += 4) for (j = 0; j < PS_SETS; j++) {
		pm_from_spec("A:q", &m);
		pm_set_group(&m, i, j);
		ck(pm_set_of(&m, i) == j && m.key[PM_A] == pm_key_find("q"), pm_set_name(j));
		pm_to_spec(&m, spec, sizeof spec);
		pm_from_spec(spec, &back);
		ck(!memcmp(&m, &back, sizeof m), "a set kept and read back");
	}
	/* the longest there can be fits what keeps it (512) */
	for (i = 0; i < PM_SLOTS; i++) m.key[i] = pm_key_find("numpadenter");
	pm_to_spec(&m, spec, sizeof spec);
	pm_from_spec(spec, &back);
	ck(!memcmp(&m, &back, sizeof m), "every button changed is kept whole");
	/* words nobody wrote */
	pm_from_spec("A:nokey Q:a X B: DU:mouse  START:none", &m);
	ck(m.key[PM_A] == PK_OWN && m.key[PM_DPAD] == PK_OWN && m.key[PM_START] == PK_NOTHING, "a word not known is the port's own");
}

static void keys(void)
{
	bool seen[512] = { false };
	int stack[512], n = 0, i, d, row, x, u, w, w0 = 0;

	stack[n++] = PK_OWN; seen[PK_OWN + 2] = true;
	while (n) {
		int k = stack[--n];

		for (d = 0; d < 4; d++) {
			int to = pm_key_step(k, d == 0 ? -1 : d == 1, d == 2 ? -1 : d == 3);

			if (d < 2) ck(pm_key_step(to, d == 0 ? 1 : -1, 0) == k, "left undoes right");
			if (!seen[to + 2]) { seen[to + 2] = true; stack[n++] = to; }
		}
	}
	for (i = PK_NOTHING; i < pm_keys(); i++) {
		ck(seen[i + 2], "every key can be reached");
		pm_key_at(i, &row, &x, &u, &w);
		if (!w0) w0 = w;
		ck(w == w0 && row < PM_KEY_ROWS && x + u <= w, "the rows are one width");
		if (i >= 0) ck(pm_key_find(pm_key(i)->name) == i, "each key's name is its own");
	}
}

int main(int argc, char **argv)
{
	(void)argc;
	if (argc > 2) {                          /* for portmap-check.sh: the changes as the launcher writes them */
		pm_map m;

		pm_from_spec(argv[1], &m);
		return pm_write(&m, !strcmp(argv[2], "nintendo"), stdout) ? 0 : 1;
	}
	snprintf(dir, sizeof dir, "/tmp/portmap-check.XXXXXX");
	if (!mkdtemp(dir)) return 1;
	lists(); found(); rows(); keys();
	(void)argv;
	printf("port button mapping: %s\n", bad ? "FAILED" : "ok");
	return bad != 0;
}
