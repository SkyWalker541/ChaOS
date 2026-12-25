/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CHAOS_ARTFIND_H
#define CHAOS_ARTFIND_H

#include <stdbool.h>
#include <stddef.h>

/* ChaOS: CHANGE ARTWORK, for Muse's albums and songs and Lore's books, the way
 * a game's box art is replaced (the maintainer, 2026-12-24). Album Art
 * (museart.h) picks one record by itself; here every likely one is offered and
 * the player picks.
 *
 * Music asks MusicBrainz for releases, the request Album Art makes, and takes
 * each one's release group's front cover from the Cover Art Archive. Books ask
 * Open Library, whose covers are by number. Neither needs a key.
 *
 * What is chosen goes where that cover has always been kept: `base` and .jpg
 * or .png in the .media folder beside the music (ml_cover_base). */

#define ARTFIND_MAX 24

typedef struct {
	char title[160];     /* the record's or the book's */
	char by[160];        /* its artist or author, and the year */
	char url[256];       /* the picture */
} artfind_item;

/* The search for the words a player typed or the names Muse knows: every word
 * in the title or the artist, in any order. False when there is no word in it.
 * Pure. */
bool artfind_url(bool book, const char *words, char *out, size_t n);

/* What the reply offers, best first, each record once. Pure. */
int artfind_parse(bool book, const char *json, size_t len, artfind_item *out, int max);

/* A name less what an edition or a rip adds: one trailing "(...)" or "[...]".
 * False when that leaves it as it was. Pure. */
bool artfind_plain(const char *in, char *out, size_t n);

/* A string cut short, less the piece of a character left at its end. Pure. */
void artfind_whole(char *s);

/* `src`, a JPEG or a PNG, made the cover at `base`: copied beside it, renamed
 * over it once whole, and the other kind's file removed after, so there is
 * always a whole cover. '\0' when it couldn't be, else 'j' or 'p'. */
char artfind_put(const char *base, const char *src);

/* The cover at `base` removed, so Muse takes the music's own again. False when
 * one is there and couldn't be. */
bool artfind_clear(const char *base);

#endif
