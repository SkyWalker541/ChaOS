/* SPDX-License-Identifier: GPL-3.0-or-later */
/* See stslot.h. */
#include "stslot.h"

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

/* A whole copy, or none: written beside `to` and renamed over it */
static bool copy(const char *from, const char *to)
{
	char tmp[1100], buf[65536];
	FILE *a, *b;
	size_t k;
	bool ok = true;

	snprintf(tmp, sizeof tmp, "%s.part", to);
	if (!(a = fopen(from, "rb"))) return false;
	if (!(b = fopen(tmp, "wb"))) { fclose(a); return false; }
	while ((k = fread(buf, 1, sizeof buf, a)) > 0)
		if (fwrite(buf, 1, k, b) != k) { ok = false; break; }
	if (ferror(a)) ok = false;
	fclose(a);
	if (fclose(b) != 0) ok = false;
	if (ok && rename(tmp, to) != 0) ok = false;
	if (!ok) unlink(tmp);
	return ok;
}

static void keep_paths(st_undo *u, const char *dir)
{
	snprintf(u->keep, sizeof u->keep, "%s/undo-save.state", dir);
	snprintf(u->keep_bmp, sizeof u->keep_bmp, "%s/undo-save.bmp", dir);
}

/* The slot is never moved or emptied to make the copy: it holds a whole
 * state from start to end, so a crash or a power cut at any moment of a save
 * or an undo leaves the player a save (the separate review of 2026-12-04
 * found two moments where moving it aside first could lose both) */
bool st_save_begin(st_undo *u, const char *dir, const char *state, const char *bmp)
{
	mkdir(dir, 0755);
	st_undo_forget(u, dir);
	keep_paths(u, dir);
	snprintf(u->state, sizeof u->state, "%s", state);
	snprintf(u->bmp, sizeof u->bmp, "%s", bmp ? bmp : "");
	u->kept = exists(u->state);
	if (u->kept && !copy(u->state, u->keep)) {
		u->state[0] = u->bmp[0] = '\0';   /* this save goes on without an undo */
		u->kept = false;
		u->pending = true;
		return false;
	}
	u->kept_bmp = exists(u->bmp) && copy(u->bmp, u->keep_bmp);
	u->pending = true;
	return true;
}

void st_save_end(st_undo *u, bool saved)
{
	if (!u->pending) return;
	u->pending = false;
	if (saved) { u->live = u->state[0] != '\0'; return; }
	/* Diatom writes a state whole or not at all (save.c, write_atomic), so
	 * the slot still holds what it had; its picture may be the paused frame
	 * the menu copied for this save, and goes back too */
	if (u->bmp[0]) {
		if (u->kept_bmp) rename(u->keep_bmp, u->bmp);
		else             unlink(u->bmp);
	}
	unlink(u->keep);
	unlink(u->keep_bmp);
	u->kept = u->kept_bmp = false;
	u->live = false;
}

/* The slot and its other version change places. The slot is replaced by a
 * rename, never emptied first: a crash leaves it one version or the other,
 * whole, and at worst the other version gone from keep (st_undo_forget never
 * touches a slot). */
static bool swap(const char *slot, const char *keep, bool *kept)
{
	char nxt[1100];
	bool here = exists(slot);

	snprintf(nxt, sizeof nxt, "%s.next", keep);
	if (here && !copy(slot, nxt)) return false;
	if (*kept) {
		if (rename(keep, slot) != 0) { unlink(nxt); return false; }
	} else if (here && unlink(slot) != 0) {
		unlink(nxt);
		return false;
	}
	if (here && rename(nxt, keep) != 0) { *kept = false; return true; }
	*kept = here;
	return true;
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
	static const char *const tail[] = { "", ".part", ".next", ".next.part" };
	char p[1100];
	unsigned i;

	keep_paths(u, dir);
	/* only the copies: a slot is never touched here */
	for (i = 0; i < sizeof tail / sizeof tail[0]; i++) {
		snprintf(p, sizeof p, "%s%s", u->keep, tail[i]);
		unlink(p);
		snprintf(p, sizeof p, "%s%s", u->keep_bmp, tail[i]);
		unlink(p);
	}
	u->kept = u->kept_bmp = u->live = u->pending = false;
	u->state[0] = u->bmp[0] = '\0';
}
