/* SPDX-License-Identifier: GPL-3.0-or-later */
/* See stslot.h. */
#include "stslot.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

int st_slot_step(int cur, int dir, int slots)
{
	if (slots < 1) return 1;
	if (cur < 1 || cur > slots) cur = 1;
	cur += dir < 0 ? -1 : 1;
	if (cur < 1) cur = slots;
	if (cur > slots) cur = 1;
	return cur;
}

void st_age(time_t then, time_t now, char *out, size_t n)
{
	double d = difftime(now, then);
	long m = (long)(d / 60), h = (long)(d / 3600), days;
	struct tm a, b;

	if (d < 60) { snprintf(out, n, "just now"); return; }
	if (m < 60) { snprintf(out, n, "%ld min ago", m); return; }
	if (h < 24) { snprintf(out, n, "%ld h ago", h); return; }
	/* by the calendar from here, so a save from 11 pm is "yesterday" at 9 am */
	if (!localtime_r(&then, &a) || !localtime_r(&now, &b)) { snprintf(out, n, "%ld h ago", h); return; }
	a.tm_hour = b.tm_hour = 12;
	a.tm_min = b.tm_min = a.tm_sec = b.tm_sec = 0;
	days = (long)(difftime(mktime(&b), mktime(&a)) / 86400.0 + 0.5);
	if (days <= 1) snprintf(out, n, "yesterday");
	else if (days < 7) snprintf(out, n, "%ld days ago", days);
	else strftime(out, n, "%b %e", &a);
	/* "Oct  4": strftime's %e pads with a space */
	{
		char *sp = strstr(out, "  ");
		if (sp) memmove(sp, sp + 1, strlen(sp));
	}
}

static bool exists(const char *p)
{
	struct stat st;
	return p[0] && stat(p, &st) == 0;
}

/* One card, so a rename; a copy and an unlink if the two are ever on
 * different filesystems */
static bool move(const char *from, const char *to)
{
	FILE *a, *b;
	char buf[65536];
	size_t k;
	bool ok = true;

	if (rename(from, to) == 0) return true;
	if (errno != EXDEV) return false;
	if (!(a = fopen(from, "rb"))) return false;
	if (!(b = fopen(to, "wb"))) { fclose(a); return false; }
	while ((k = fread(buf, 1, sizeof buf, a)) > 0)
		if (fwrite(buf, 1, k, b) != k) { ok = false; break; }
	fclose(a);
	if (fclose(b) != 0) ok = false;
	if (!ok) { unlink(to); return false; }
	return unlink(from) == 0;
}

static void keep_paths(st_undo *u, const char *dir)
{
	snprintf(u->keep, sizeof u->keep, "%s/undo-save.state", dir);
	snprintf(u->keep_bmp, sizeof u->keep_bmp, "%s/undo-save.bmp", dir);
}

/* While a SAVE is out, which slot the kept files came from: a crash or a
 * power cut between moving them aside and Diatom's write leaves the slot
 * empty and the only copy here, and the next game's st_undo_forget puts it
 * back rather than deleting it. Gone once the save is answered. */
static void flight_path(const char *dir, char *out, size_t n)
{
	snprintf(out, n, "%s/undo-save.from", dir);
}

bool st_save_begin(st_undo *u, const char *dir, const char *state, const char *bmp)
{
	mkdir(dir, 0755);
	st_undo_forget(u, dir);
	keep_paths(u, dir);
	snprintf(u->state, sizeof u->state, "%s", state);
	snprintf(u->bmp, sizeof u->bmp, "%s", bmp ? bmp : "");
	u->kept = exists(u->state);
	if (u->kept && !move(u->state, u->keep)) {
		u->kept = false;
		u->state[0] = '\0';   /* nothing to undo for this save */
		return false;
	}
	u->kept_bmp = exists(u->bmp);
	if (u->kept_bmp && !move(u->bmp, u->keep_bmp)) u->kept_bmp = false;
	u->pending = true;
	if (u->kept) {
		char fp[1100];
		FILE *f;

		flight_path(dir, fp, sizeof fp);
		if ((f = fopen(fp, "w"))) {
			fprintf(f, "%s\n%s\n", u->state, u->kept_bmp ? u->bmp : "");
			fclose(f);
		}
	}
	return true;
}

void st_save_end(st_undo *u, bool saved)
{
	if (!u->pending) return;
	u->pending = false;
	{
		/* keep's own folder: the marker sits beside it */
		char fp[1100], *sl;

		snprintf(fp, sizeof fp, "%s", u->keep);
		if ((sl = strrchr(fp, '/'))) {
			*sl = '\0';
			strncat(fp, "/undo-save.from", sizeof fp - strlen(fp) - 1);
			unlink(fp);
		}
	}
	if (saved) { u->live = true; return; }
	/* Diatom writes a state whole or not at all (save.c, write_atomic), so
	 * the slot is as it was before the save: the kept files go back */
	if (u->kept && !exists(u->state)) move(u->keep, u->state);
	if (u->bmp[0]) {
		/* the paused frame the menu copied for this save, then the old one */
		unlink(u->bmp);
		if (u->kept_bmp) move(u->keep_bmp, u->bmp);
	}
	u->kept = u->kept_bmp = false;
	u->live = false;
}

/* a and its kept version change places; either may be absent */
static bool swap(const char *slot, const char *keep, bool *kept)
{
	char tmp[1100];
	bool here = exists(slot), ok = true;

	snprintf(tmp, sizeof tmp, "%s.swap", keep);
	if (here && !move(slot, tmp)) return false;
	if (*kept && !move(keep, slot)) {
		if (here) move(tmp, slot);
		return false;
	}
	if (here && !move(tmp, keep)) ok = false;
	*kept = here;
	return ok;
}

bool st_undo_swap(st_undo *u)
{
	bool ok;

	if (!u->live || u->pending) return false;
	ok = swap(u->state, u->keep, &u->kept);
	if (ok && u->bmp[0]) swap(u->bmp, u->keep_bmp, &u->kept_bmp);
	return ok;
}

void st_undo_forget(st_undo *u, const char *dir)
{
	char p[1100];
	FILE *f;

	keep_paths(u, dir);
	/* a save cut short (see flight_path): its slot gets back what it had */
	flight_path(dir, p, sizeof p);
	if ((f = fopen(p, "r"))) {
		char st[1100] = "", bm[1100] = "";

		if (fgets(st, sizeof st, f)) st[strcspn(st, "\n")] = '\0';
		if (fgets(bm, sizeof bm, f)) bm[strcspn(bm, "\n")] = '\0';
		fclose(f);
		if (st[0] && !exists(st) && exists(u->keep)) {
			move(u->keep, st);
			if (bm[0] && exists(u->keep_bmp)) {
				unlink(bm);
				move(u->keep_bmp, bm);
			}
		}
		unlink(p);
	}
	unlink(u->keep);
	unlink(u->keep_bmp);
	snprintf(p, sizeof p, "%s.swap", u->keep);
	unlink(p);
	snprintf(p, sizeof p, "%s.swap", u->keep_bmp);
	unlink(p);
	u->kept = u->kept_bmp = u->live = u->pending = false;
	u->state[0] = u->bmp[0] = '\0';
}
