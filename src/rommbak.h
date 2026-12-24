/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CHAOS_ROMMBAK_H
#define CHAOS_ROMMBAK_H

#include <stdbool.h>
#include <stddef.h>
#include <time.h>

/* ChaOS: what RomM's Sync Saves replaces, kept first (2.8.10-test).
 *
 * A save or state the server's replaces is copied to Saves/.romm-backup (a
 * state to its States), the copy read back, and only then is the server's put
 * in its place, by one rename in the same folder: the player's own is under
 * its name until that moment. A state of the server's about to be replaced
 * from here is fetched into the same place first. What can't be kept isn't
 * replaced, and is tried again at the next sync.
 *
 * Until 2.8.10-test the backup was a rename nobody looked at: States was made
 * without .romm-backup, so it failed for every state until a save had been
 * replaced, and the state was replaced all the same.
 *
 * Nothing in ChaOS reads the backups: they are the player's, named
 * <name>.<time> with the ending they had. SDL-free: tools/rommbak-check.c,
 * and tools/rommsync-check.py on the launcher. */

typedef enum {
	RBK_OK,
	RBK_FULL,      /* no room on the card */
	RBK_NET,       /* the server's didn't come, twice */
	RBK_CARD,      /* the card wouldn't keep it or put it in place */
	RBK_CHANGED,   /* the one here changed meanwhile (Syncthing): left */
	RBK_SAME       /* rbk_keep_server: the server has the same one already */
} rbk_result;

/* The server's file into `to`; false if it didn't come */
typedef bool (*rbk_fetch)(void *ctx, const char *to);

/* At the start of a sync: .romm-backup and its States made, and there */
bool rbk_ready(const char *saves);

/* A free path in `dir` for "<head>.<time><tail>", `head` cut between letters
 * and given a code of its whole self when the name would pass the 255 bytes
 * a name can have. Never a file already there. */
bool rbk_name(const char *dir, const char *head, const char *tail, time_t when, char *out, size_t n);

/* The server's in place of `path`, which is kept in `bdir` if it is there.
 * `size`: the server's file's, for the room it needs; 0 if not known. */
rbk_result rbk_replace(const char *bdir, const char *path, const char *head, const char *tail,
                       time_t when, long size, rbk_fetch get, void *ctx);

/* A copy of `path` in `bdir`, dated and named as rbk_replace's; the one there
 * already if it was kept before. For a state about to be written over with
 * nothing of a server's in it (a resume left for a newer save). */
rbk_result rbk_keep(const char *bdir, const char *path, const char *head, const char *tail);

/* The server's own, kept in `bdir`, before `mine` goes over it. `when` is the
 * server's date for it and `id` its number there, which name the backup: one
 * kept already, by its content, isn't kept again, however often the upload
 * after it fails. */
rbk_result rbk_keep_server(const char *bdir, const char *mine, const char *head, const char *tail,
                           time_t when, int id, long size, rbk_fetch get, void *ctx);

#endif
