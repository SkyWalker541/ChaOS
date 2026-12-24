/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: when a game starts from its save and not where it was left
 * (src/resumepick.h). Until 2.9.3-test it was always where it was left: a save
 * synced from another device was passed over for an older resume, and on the
 * NES the old save went back over it. */
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "../src/resumepick.h"

static int fails;
static char srm[300], st[300];
#define CK(want, what) do { if (rsp_save_newer(srm, st, noted) != (want)) { fails++; printf("  FAIL %s\n", what); } } while (0)

static void put(const char *p, const char *text, time_t when)
{
	struct timespec t[2] = { { .tv_sec = when }, { .tv_sec = when } };
	FILE *f = fopen(p, "w");

	if (!f || fputs(text, f) < 0 || fclose(f) || utimensat(AT_FDCWD, p, t, 0)) { printf("  FAIL can't write %s\n", p); fails++; }
}

int main(int argc, char **argv)
{
	const time_t T = 1798000000;
	char noted[RSP_NOTE] = "", other[RSP_NOTE];

	snprintf(srm, sizeof srm, "%s/g.srm", argc > 1 ? argv[1] : "/tmp");
	snprintf(st, sizeof st, "%s/g.gb.auto.state", argc > 1 ? argv[1] : "/tmp");
	unlink(srm); unlink(st);

	CK(false, "neither there");
	put(srm, "SAVE", T);
	CK(false, "no resume: nothing to choose");
	rsp_note(srm, noted);
	if (strlen(noted) != 32) { fails++; printf("  FAIL a note of the save: %s\n", noted); }

	/* an ordinary end: the save, then the state, the same second or later */
	put(st, "STATE", T);
	CK(false, "left in the same second");
	put(st, "STATE", T + 900);
	CK(false, "a save made long before the end");
	put(st, "STATE", T - 2);
	CK(false, "two seconds, all a card's dates tell apart");

	/* brought from another device since */
	put(srm, "FROM THE OTHER", T + 2000);
	CK(true, "a newer save from elsewhere");
	noted[0] = '\0';
	CK(true, "and with nothing noted yet (the first start after the update)");
	rsp_note(srm, noted);
	CK(false, "the one it was left with, its date moved by a copy of the card");
	put(srm, "FROM THE OTHER", T - 9000);
	CK(false, "or moved back");
	put(srm, "OLDER FROM ELSEWHERE", T - 5000);
	CK(false, "an older save from elsewhere: where it was left");

	put(srm, "", T + 9000);
	CK(false, "an empty save is none");
	unlink(srm);
	rsp_note(srm, other);
	if (other[0]) { fails++; printf("  FAIL a note of no save\n"); }
	CK(false, "no save");
	put(srm, "NEW", T + 9000);
	put(st, "", T);
	CK(false, "an empty state is none: it starts from the save anyway");
	unlink(srm); unlink(st);
	if (!fails) printf("ok: a newer save from another device is started from, any other goes on where it was left\n");
	return fails != 0;
}
