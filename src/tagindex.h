/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CHAOS_TAGINDEX_H
#define CHAOS_TAGINDEX_H

#include <stdbool.h>

#include "tags.h"

/* ChaOS: WHAT EACH SONG'S TAGS SAY, kept, for Muse Classic (the iPod work,
 * the maintainer's call 2026-12-18): its track and disc numbers, genre,
 * composer, album artist, year and title, so its lists can go by them
 * (Genres, Composers, an album in track order) without reading every file
 * at every start.
 *
 * One line a song in a file of its own (.userdata/<device>/muse-tags.tsv),
 * the song's path on the card, its size and time, then the fields, tab
 * between them. A song whose size or time changed is read again. The file is
 * only a cache: deleting it loses nothing, and the library is the folders as
 * before. Written through a temporary name and a rename, so it is never half
 * there.
 *
 * Pure: files only, so tools/tagindex-check.c can build and break one. */

typedef struct {
	char *path;               /* relative to the card, "Music/..." */
	long long size, mtime;
	int  track, disc;
	char year[8];
	char *genre, *composer, *album_artist, *title;
	char *artist, *album;     /* ChaOS: a Single's own, shown for it (2026-12-19) */
	bool picture;             /* ChaOS: carries its own picture (tags.h) */
	bool seen;                /* found on the card in this pass */
} ti_entry;

typedef struct {
	ti_entry *e;              /* sorted by path */
	int n, cap;
	bool dirty;               /* changed since it was read or written */
} ti_index;

/* The index in `file`, or an empty one when there is none or it can't be
 * read; lines that don't parse are left out. False only without memory. */
bool ti_load(ti_index *ix, const char *file);
/* Write it, the entries not seen dropped when `drop_unseen`. False when it
 * could not be written; the old file is left as it was then. */
bool ti_save(ti_index *ix, const char *file, bool drop_unseen);
void ti_free(ti_index *ix);

/* The entry for `path`, or NULL */
ti_entry *ti_find(ti_index *ix, const char *path);
/* Whether `path` must be read: not there, or its size or time are new. */
bool ti_stale(ti_index *ix, const char *path, long long size, long long mtime);
/* `path`'s fields from `t` (NULL: a file with no tags), kept; NULL when there
 * was no memory */
ti_entry *ti_put(ti_index *ix, const char *path, long long size, long long mtime,
                 const file_tags *t);

#endif
