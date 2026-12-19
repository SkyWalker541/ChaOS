/* SPDX-License-Identifier: GPL-3.0-or-later */
/* See tagindex.h. */
#include "tagindex.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TI_LINE 2048

static char *dup_clean(const char *s)
{
	char *d = strdup(s ? s : ""), *p;

	/* a tab or a line's end is the file's own structure */
	for (p = d; d && *p; p++) if (*p == '\t' || *p == '\n' || *p == '\r') *p = ' ';
	return d;
}

static void entry_free(ti_entry *e)
{
	free(e->path); free(e->genre); free(e->composer); free(e->album_artist); free(e->title);
	free(e->artist); free(e->album);
	memset(e, 0, sizeof *e);
}

void ti_free(ti_index *ix)
{
	int i;

	for (i = 0; i < ix->n; i++) entry_free(&ix->e[i]);
	free(ix->e);
	memset(ix, 0, sizeof *ix);
}

/* Where `path` is or would go */
static int where(const ti_index *ix, const char *path, bool *found)
{
	int lo = 0, hi = ix->n;

	*found = false;
	while (lo < hi) {
		int mid = (lo + hi) / 2, c = strcmp(ix->e[mid].path, path);

		if (!c) { *found = true; return mid; }
		if (c < 0) lo = mid + 1; else hi = mid;
	}
	return lo;
}

ti_entry *ti_find(ti_index *ix, const char *path)
{
	bool found;
	int k = where(ix, path, &found);

	return found ? &ix->e[k] : NULL;
}

bool ti_stale(ti_index *ix, const char *path, long long size, long long mtime)
{
	ti_entry *e = ti_find(ix, path);

	if (e) e->seen = true;
	return !e || e->size != size || e->mtime != mtime;
}

ti_entry *ti_put(ti_index *ix, const char *path, long long size, long long mtime,
                 const file_tags *t)
{
	bool found;
	int k = where(ix, path, &found);
	ti_entry n, *e;

	/* a path the file could not hold as it is is not kept: cleaned, it
	 * would be filed out of order (the separate review; FAT and exFAT
	 * have no such names) */
	if (strpbrk(path, "\t\n\r")) return NULL;
	memset(&n, 0, sizeof n);
	n.path = dup_clean(path);
	n.genre = dup_clean(t ? t->genre : "");
	n.composer = dup_clean(t ? t->composer : "");
	n.album_artist = dup_clean(t ? t->album_artist : "");
	n.title = dup_clean(t ? t->title : "");
	n.artist = dup_clean(t ? t->artist : "");
	n.album = dup_clean(t ? t->album : "");
	if (!n.path || !n.genre || !n.composer || !n.album_artist || !n.title || !n.artist || !n.album) {
		entry_free(&n);
		return NULL;
	}
	n.size = size;
	n.mtime = mtime;
	n.track = t ? t->track : 0;
	n.disc = t ? t->disc : 0;
	n.picture = t && t->picture;
	snprintf(n.year, sizeof n.year, "%s", t ? t->year : "");
	n.seen = true;
	if (found) {
		entry_free(&ix->e[k]);
		ix->e[k] = n;
	} else {
		if (ix->n == ix->cap) {
			int cap = ix->cap ? ix->cap * 2 : 256;
			ti_entry *more = realloc(ix->e, (size_t)cap * sizeof *more);

			if (!more) { entry_free(&n); return NULL; }
			ix->e = more;
			ix->cap = cap;
		}
		memmove(&ix->e[k + 1], &ix->e[k], (size_t)(ix->n - k) * sizeof *ix->e);
		ix->e[k] = n;
		ix->n++;
	}
	ix->dirty = true;
	e = &ix->e[k];
	return e;
}

/* The next tab-ended field of `*p`, cut there */
static char *field(char **p)
{
	char *s = *p, *t;

	if (!s) return NULL;
	if ((t = strchr(s, '\t'))) { *t = '\0'; *p = t + 1; }
	else { s[strcspn(s, "\r\n")] = '\0'; *p = NULL; }
	return s;
}

bool ti_load(ti_index *ix, const char *file)
{
	FILE *f;
	char line[TI_LINE];

	memset(ix, 0, sizeof *ix);
	if (!(f = fopen(file, "r"))) return true;
	while (fgets(line, sizeof line, f)) {
		char *p = line, *path, *size, *mt, *tr, *dc, *yr, *ge, *co, *aa, *ti, *ar, *al, *pc;
		file_tags t;
		ti_entry *e;

		if (!strchr(line, '\n')) {          /* longer than a line: passed over */
			int c;

			while ((c = fgetc(f)) != EOF && c != '\n') { }
			continue;
		}
		path = field(&p); size = field(&p); mt = field(&p); tr = field(&p); dc = field(&p);
		yr = field(&p); ge = field(&p); co = field(&p); aa = field(&p); ti = field(&p);
		ar = field(&p); al = field(&p); pc = field(&p);
		/* a line from before the artist and album were kept (2.9.2-test
		 * image 5), or whether it has a picture (image 6), is passed over,
		 * so its song is read again */
		if (!pc || !path[0] || strpbrk(path, "\r\n")) continue;
		memset(&t, 0, sizeof t);
		t.track = atoi(tr);
		t.disc = atoi(dc);
		snprintf(t.year, sizeof t.year, "%s", yr);
		snprintf(t.genre, sizeof t.genre, "%s", ge);
		snprintf(t.composer, sizeof t.composer, "%s", co);
		snprintf(t.album_artist, sizeof t.album_artist, "%s", aa);
		snprintf(t.title, sizeof t.title, "%s", ti);
		snprintf(t.artist, sizeof t.artist, "%s", ar);
		snprintf(t.album, sizeof t.album, "%s", al);
		t.picture = pc[0] == '1';
		/* out of memory: nothing half-built kept (the separate review) */
		if (!(e = ti_put(ix, path, atoll(size), atoll(mt), &t))) { fclose(f); ti_free(ix); return false; }
		e->seen = false;
	}
	fclose(f);
	ix->dirty = false;
	return true;
}

bool ti_save(ti_index *ix, const char *file, bool drop_unseen)
{
	char tmp[1024];
	FILE *f;
	int i, k = 0;
	bool ok;

	if (drop_unseen) {
		for (i = 0; i < ix->n; i++) {
			if (!ix->e[i].seen) { entry_free(&ix->e[i]); ix->dirty = true; continue; }
			ix->e[k++] = ix->e[i];
		}
		ix->n = k;
	}
	if (snprintf(tmp, sizeof tmp, "%s.new", file) >= (int)sizeof tmp) return false;
	if (!(f = fopen(tmp, "w"))) return false;
	for (i = 0; i < ix->n; i++) {
		const ti_entry *e = &ix->e[i];

		fprintf(f, "%s\t%lld\t%lld\t%d\t%d\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%d\n", e->path, e->size,
		        e->mtime, e->track, e->disc, e->year, e->genre, e->composer, e->album_artist, e->title,
		        e->artist, e->album, e->picture);
	}
	ok = fflush(f) == 0 && !ferror(f);
	ok = fclose(f) == 0 && ok;
	if (!ok || rename(tmp, file) != 0) { remove(tmp); return false; }
	ix->dirty = false;
	return true;
}
