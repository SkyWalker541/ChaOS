/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CHAOS_CDCONV_H
#define CHAOS_CDCONV_H

#include <stdbool.h>
#include <stddef.h>

/* ChaOS: disc games made .chd files, PlayStation's and Dreamcast's.
 *
 * A .chd is one file, usually half the size or less, plays as the disc it
 * was made from and reads faster off a card. Discs come as .cue and .bin,
 * .gdi and its tracks, or .iso, often still in a .zip, which neither console
 * can play from (a Dreamcast .zip isn't even on the shelf). Found here
 * (cv_scan), then one at a time (cv_work, a process of its own):
 *
 *   unzipped, if it is in one, into Roms/<console>/.converting
 *   converted there by chdman (dist/brick/chdman, MAME's), CD deflate and
 *   FLAC, which everything that reads a .chd reads
 *   read back whole and checked against what was read in (chdman verify)
 *   put beside the original under its name, and playlists that name the
 *   original told
 *   and only then the original removed, with the tracks nothing else names.
 *
 * Stopped before that last part, by the player (a SIGTERM), an empty battery
 * or a pulled plug, the original is as it was: at worst .converting is left,
 * removed at the next look. The last part takes a second or two and isn't
 * stopped; a power cut in it is finished at the next start (cv_recover). The launcher moves what goes by the file's name (main.c, cv_records).
 * No SDL here; tools/cdconv-check.c checks it. */

#define CV_MAX  200
#define CV_WORK ".converting"

typedef enum {
	CV_DISC,        /* a .cue, .gdi or .iso */
	CV_ZIP,         /* a .zip with a disc in it */
	CV_ELSEWHERE    /* packed in a way ChaOS can't open: a computer's job */
} cv_kind;

typedef struct {
	char folder[64];             /* the console's folder in Roms */
	char file[520];              /* in it: "Game.cue", "Game/Game.gdi" */
	cv_kind kind;
	unsigned long long bytes;    /* the disc's, unpacked */
	bool clash;                  /* its .chd is there already */
} cv_item;

/* What went wrong, in cv_work's last line ("E<n>") */
enum { CV_OK, CV_FULL, CV_UNZIP, CV_NODISC, CV_CONVERT, CV_CHECK, CV_PUT,
       CV_MIXED,       /* a .zip holding more than its discs' own files */
       CV_KIND };      /* a kind of disc whose .chd wouldn't play */

/* The consoles', NULL after */
extern const char *const CV_FOLDERS[];

/* The discs to convert in Roms/<folder>; how many, up to max */
int cv_scan(const char *roms, const char *folder, cv_item *out, int max);

/* One, whole, in the calling process. `chdman` is the program.
 * Tells `fd` how it goes, a line each: "P<0-2> <percent>" (unpacking,
 * converting, checking), "D<was>\t<now>" for each file that took another's
 * place, in the console's folder, and "E<reason>" last. */
int cv_work(const char *roms, const cv_item *it, const char *chdman, int fd);

/* A disc's conversion a power cut stopped in its last part, finished: what was
 * what is now, for what goes by the name. 1 for one finished, 0 for none, as
 * nearly always: cv_clean after either. -1 for one that can't be finished yet,
 * the card full, say: nothing is cleared, and the next start tries again.
 * `n` is the size of both names. */
int cv_recover(const char *roms, const char *folder, char *was, char *now, size_t n);

/* What a work left behind: its journal, once that is dealt with, or what it
 * was at when it was stopped */
void cv_clean(const char *roms, const char *folder);

/* The files a .cue or .gdi names, in its own folder: how many of `max` */
int cv_tracks(const char *sheet, char (*out)[256], int max);

#endif
