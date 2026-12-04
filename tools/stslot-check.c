/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: src/stslot.c - the state chords' slots and Undo Save (2.8.5-test).
 * Going round the six slots, a save's age as the note says it, and Undo Save
 * in a scratch folder: over a slot that held a save, over an empty one, a
 * save that failed, undone and undone again, and forgotten when the game
 * ends. Nothing a player saved may be lost on any of these paths. */
#include "stslot.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); \
	printf(__VA_ARGS__); printf("\n"); } } while (0)

static void put(const char *p, const char *s)
{
	FILE *f = fopen(p, "w");
	if (f) { fputs(s, f); fclose(f); }
}

/* the file's contents, or "" for none */
static const char *got(const char *p)
{
	static char b[64];
	FILE *f = fopen(p, "r");
	size_t n;

	b[0] = '\0';
	if (!f) return b;
	n = fread(b, 1, sizeof b - 1, f);
	b[n] = '\0';
	fclose(f);
	return b;
}

static int files_in(const char *dir)
{
	char cmd[1200];
	FILE *p;
	int n = 0;

	snprintf(cmd, sizeof cmd, "ls -A %s 2>/dev/null | wc -l", dir);
	if ((p = popen(cmd, "r"))) { if (fscanf(p, "%d", &n) != 1) n = -1; pclose(p); }
	return n;
}

static void age(long ago, const char *want)
{
	char out[32];
	time_t now = time(NULL);

	st_age(now - ago, now, out, sizeof out);
	CHECK(!strcmp(out, want), "%ld s ago reads \"%s\", not \"%s\"", ago, want, out);
}

int main(void)
{
	char d[] = "/tmp/stslot-check-XXXXXX", slot[600], bmp[600], keep[600];
	st_undo u;
	int i, s;

	printf("stslot: going round the slots\n");
	CHECK(st_slot_step(1, 1, 6) == 2, "1 then 2");
	CHECK(st_slot_step(6, 1, 6) == 1, "6 goes round to 1");
	CHECK(st_slot_step(1, -1, 6) == 6, "1 goes back round to 6");
	CHECK(st_slot_step(0, 1, 6) == 2 && st_slot_step(9, -1, 6) == 6,
	      "a slot out of range is taken as 1");
	for (s = 1, i = 0; i < 6; i++) s = st_slot_step(s, 1, 6);
	CHECK(s == 1, "six steps come back to the start");

	printf("stslot: how old a save is\n");
	age(5, "just now");
	age(-300, "just now");   /* a clock set back */
	age(5 * 60, "5 min ago");
	age(2 * 3600 + 59, "2 h ago");
	{
		char out[32];
		time_t now = time(NULL), then = now - 40L * 86400;
		struct tm t;
		char want[32];

		localtime_r(&then, &t);
		strftime(want, sizeof want, "%b %e", &t);
		if (want[3] == ' ' && want[4] == ' ') memmove(want + 4, want + 5, strlen(want + 4));
		st_age(then, now, out, sizeof out);
		CHECK(!strcmp(out, want), "40 days back is a date (\"%s\", want \"%s\")", out, want);
		st_age(now - 3L * 86400, now, out, sizeof out);
		CHECK(!strcmp(out, "3 days ago"), "three days back (\"%s\")", out);
	}

	if (!mkdtemp(d)) return 1;
	snprintf(slot, sizeof slot, "%s/game.3.state", d);
	snprintf(bmp, sizeof bmp, "%s/game.3.bmp", d);
	snprintf(keep, sizeof keep, "%s/undo", d);
	memset(&u, 0, sizeof u);

	printf("stslot: Undo Save over a slot that held a save\n");
	put(slot, "old"); put(bmp, "oldpic");
	CHECK(st_save_begin(&u, keep, slot, bmp), "the old save is moved aside");
	CHECK(!u.live, "nothing to undo before the save is answered");
	put(slot, "new"); put(bmp, "newpic");   /* Diatom's SAVE, the menu's frame */
	st_save_end(&u, true);
	CHECK(u.live, "SAVED: there is something to undo");
	CHECK(st_undo_swap(&u), "Undo Save");
	CHECK(!strcmp(got(slot), "old") && !strcmp(got(bmp), "oldpic"), "puts the old save and its picture back");
	CHECK(st_undo_swap(&u), "Undo Save again");
	CHECK(!strcmp(got(slot), "new") && !strcmp(got(bmp), "newpic"), "brings the new one back");
	st_undo_swap(&u);
	CHECK(!strcmp(got(slot), "old"), "and back again, as often as asked");

	printf("stslot: a new save forgets the last undo\n");
	CHECK(st_save_begin(&u, keep, slot, bmp), "a second save");
	put(slot, "newer");
	st_save_end(&u, true);
	st_undo_swap(&u);
	CHECK(!strcmp(got(slot), "old"), "undoes to what this save replaced");

	printf("stslot: Undo Save over an empty slot\n");
	unlink(slot); unlink(bmp);
	st_save_begin(&u, keep, slot, bmp);
	put(slot, "first"); put(bmp, "firstpic");
	st_save_end(&u, true);
	CHECK(st_undo_swap(&u), "Undo Save");
	CHECK(access(slot, F_OK) != 0 && access(bmp, F_OK) != 0, "empties the slot again");
	CHECK(st_undo_swap(&u) && !strcmp(got(slot), "first") && !strcmp(got(bmp), "firstpic"),
	      "and again brings the save back");

	printf("stslot: a save that failed\n");
	put(slot, "kept"); put(bmp, "keptpic");
	st_save_begin(&u, keep, slot, bmp);
	put(bmp, "pausedframe");                 /* the menu copied its frame */
	st_save_end(&u, false);                 /* ERROR save_failed: no state written */
	CHECK(!strcmp(got(slot), "kept") && !strcmp(got(bmp), "keptpic"),
	      "the slot is as it was, picture and all");
	CHECK(!u.live && !st_undo_swap(&u), "and there is nothing to undo");
	unlink(slot); unlink(bmp);
	st_save_begin(&u, keep, slot, bmp);
	st_save_end(&u, false);
	CHECK(access(slot, F_OK) != 0, "an empty slot stays empty");

	printf("stslot: the game ends\n");
	put(slot, "a");
	st_save_begin(&u, keep, slot, bmp);
	put(slot, "b");
	st_save_end(&u, true);
	st_undo_forget(&u, keep);
	CHECK(!u.live && !st_undo_swap(&u), "nothing to undo in the next game");
	CHECK(files_in(keep) == 0, "nothing kept aside on the card (%d left)", files_in(keep));
	CHECK(!strcmp(got(slot), "b"), "and the slot keeps the last save");

	printf("stslot: cut short by a crash or a power cut\n");
	put(slot, "precious"); put(bmp, "preciouspic");
	memset(&u, 0, sizeof u);
	st_save_begin(&u, keep, slot, bmp);   /* Diatom never writes */
	CHECK(!strcmp(got(slot), "precious"), "the slot keeps its save while one is out");
	memset(&u, 0, sizeof u);              /* the launcher is gone too */
	st_undo_forget(&u, keep);             /* the next game starts */
	CHECK(!strcmp(got(slot), "precious") && !strcmp(got(bmp), "preciouspic"),
	      "and the next game leaves it be (\"%s\")", got(slot));
	CHECK(files_in(keep) == 0, "nothing left aside (%d)", files_in(keep));
	/* an undo cut short at each of its steps: the slot is a whole version */
	{
		char nxt[720], kp[700];

		snprintf(kp, sizeof kp, "%s/undo-save.state", keep);
		snprintf(nxt, sizeof nxt, "%s.next", kp);
		put(slot, "new"); put(kp, "old"); put(nxt, "new");   /* copied, then cut */
		memset(&u, 0, sizeof u);
		st_undo_forget(&u, keep);
		CHECK(!strcmp(got(slot), "new"), "an undo cut after its copy: the slot as it was");
		put(slot, "old"); put(nxt, "new");                   /* swapped in, then cut */
		st_undo_forget(&u, keep);
		CHECK(!strcmp(got(slot), "old") && files_in(keep) == 0,
		      "cut after the swap: the slot holds what the undo put there");
	}

	{
		char cmd[700];
		snprintf(cmd, sizeof cmd, "rm -rf %s", d);
		if (system(cmd) != 0) printf("(couldn't remove %s)\n", d);
	}
	if (fails) { printf("stslot: %d failed\n", fails); return 1; }
	printf("stslot: all passed\n");
	return 0;
}
