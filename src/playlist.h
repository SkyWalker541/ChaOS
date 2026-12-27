/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CHAOS_PLAYLIST_H
#define CHAOS_PLAYLIST_H

#include <stdbool.h>

/* ChaOS: Muse's playlists, as M3U files in Music/Playlists on the card, the
 * form other players and a computer read and write too (the maintainer,
 * 2026-12-19). Pure: files and strings, no screens.
 *
 * Songs are named as Muse names them, from the card's root ("Music/Artist/
 * Album/01 Song.mp3"). A playlist written here holds them relative to its
 * own folder ("../Artist/Album/01 Song.mp3"), one a line after #EXTM3U, so
 * the card can be moved and read elsewhere. One read here takes those, a
 * path from the card's root, a full path on the card, backslashes, a BOM
 * and CRLF ends; #EXTINF and other # lines are passed over. */

#define PL_DIR   "Music/Playlists"   /* from the card's root */
#define PL_NAME  96                  /* a name, without .m3u */
#define PL_MAX   200                 /* playlists listed */
#define PL_SONGS 5000                /* songs read from one */

/* `card` is the card's root ("/mnt/SDCARD"), with no slash at the end. */

/* The playlists' names, sorted without regard to case; .m3u and .m3u8 */
int  pl_list(const char *card, char (*names)[PL_NAME], int max);

/* A playlist's songs, from the card's root, in its order; each one and the
 * array freed with pl_free. -1 when it can't be read; 0 for an empty one. */
int  pl_read(const char *card, const char *name, char ***songs);
void pl_free(char **songs, int n);

/* The playlist written whole: the folder made when missing, then a .new
 * file renamed over it, so a pulled card keeps the old one or the new. */
bool pl_write(const char *card, const char *name, char *const *songs, int n);

/* Songs added at its end, each only once (one already in it is passed
 * over); made when it doesn't exist. How many were added, -1 on failure. */
int  pl_add(const char *card, const char *name, char *const *songs, int n);

/* The song at `index` taken out. */
bool pl_remove(const char *card, const char *name, int index);

bool pl_rename(const char *card, const char *from, const char *to);
bool pl_delete(const char *card, const char *name);
bool pl_exists(const char *card, const char *name);

/* Songs, or folders of them, renamed on the card, each from one path to another
 * from the card's root, in the order it was done: every playlist's lines
 * follow, the rest of each file kept as it is. How many lines changed. */
typedef struct { char *from, *to; } pl_move;
int  pl_follow(const char *card, const pl_move *moves, int n);

/* A name a card can hold: / \ : * ? " < > | and control characters taken
 * out, spaces and dots trimmed from the ends. False when nothing is left. */
bool pl_clean_name(const char *in, char *out, int cap);

/* A line of an M3U to a song from the card's root; false for a comment,
 * a blank or a path that leaves the card. For the check. */
bool pl_resolve(const char *card, const char *line, char *out, int cap);

#endif
