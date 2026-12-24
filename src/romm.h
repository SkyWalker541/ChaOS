/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CHAOS_ROMM_H
#define CHAOS_ROMM_H

#include <stdbool.h>
#include <stddef.h>
#include <time.h>

/* ChaOS: RomM (romm.app), a self-hosted library of games, from the Brick.
 *
 * Three things, all over RomM's own API (as its first-party handheld client,
 * Grout, uses it - github.com/rommapp/grout, MIT):
 *
 *   games   its library by system, a game downloaded onto its ChaOS shelf
 *           with its cover as the box art
 *   saves   RomM's device sync: what this Brick has, what the server has,
 *           and the server's plan of what to send which way
 *   BIOS    the firmware RomM keeps for the systems ChaOS has, into Bios/
 *
 * Signing in is RomM's own pairing: RomM 5 and later show a short code on
 * the Brick to approve in RomM's web page (the device authorization flow);
 * RomM 4 has a pairing code made in its web page and typed here. Either way
 * the Brick ends with a client token, kept in .userdata (0600), never a
 * password.
 *
 * No SDL here, and every request is blocking (the launcher runs them behind
 * a panel): `make check-romm` runs all of it against a stand-in server. */

#define ROMM_STR 256

typedef struct {
	char url[ROMM_STR];        /* the server: "http://nas.local:8080", no trailing / */
	char token[600];           /* the client token, "" when not signed in */
	char device_id[80];        /* this Brick as RomM knows it */
	char ident[80];            /* this Brick as it names itself to RomM: random,
	                            * kept across sign-outs and servers */
	char user[64];             /* whose library */
} romm_conn;

typedef struct {
	int  id;
	char slug[48];
	char fs_slug[48];
	char name[96];
	int  roms;
	int  firmware;
	const char *tag;           /* the ChaOS system it goes to (systems.cfg's), or NULL */
} romm_platform;

typedef struct {
	int  id;
	int  platform_id;
	char name[160];            /* to show */
	char fs_name[ROMM_STR];    /* its file (or folder) on the server */
	long size;
	bool multi;                /* several files: comes as one zip, unpacked to a folder */
	int  file_id;              /* the single file's, 0 for a multi-file game */
	char file_name[ROMM_STR];  /* that file's name, what lands on the card */
	char cover[ROMM_STR];      /* path_cover_small, or url_cover */
	int  nplay;                /* its files that are the game (not a manual): >1, a choice */
} romm_rom;

/* One of a game's files, for choosing which to download */
#define ROMM_FILES_MAX 32
typedef struct {
	int  id;
	long size;
	char name[ROMM_STR];
} romm_file;

typedef struct {
	int  id;
	char file_name[160];
	long size;
	char md5[40];
} romm_firmware;

/* Where it all is: `dir` is .userdata/<device>/romm */
/* A new identifier for this Brick to give RomM: random, nothing about it */
void romm_new_ident(char *out, size_t n);

bool romm_load(romm_conn *c, const char *dir);
bool romm_save(const romm_conn *c, const char *dir);
/* Signed out: the token and the device forgotten, the server kept */
void romm_forget(romm_conn *c, const char *dir);
/* "nas.local:8080" as "http://nas.local:8080", no trailing slash; false if
 * it can't be a server's address */
bool romm_set_url(romm_conn *c, const char *typed);
/* This Brick's device set to sync through RomM's API, as it does. Until
 * 2.8.14-test ChaOS registered it as push_pull, a device RomM reaches over
 * SSH, and RomM's push-pull task, where it runs, logged a warning for it at
 * each run. True once RomM has taken it. */
bool romm_set_api_mode(const romm_conn *c);
/* Whether `url` (as romm_set_url leaves it) has a RomM answering there: its
 * heartbeat, in a few seconds, not sent on elsewhere. romm_set_url keeps the
 * sign-in when only the host's case changes, or http:// becomes https://;
 * never from https:// down to http://. */
bool romm_answers(const char *url);
/* Whether two addresses are one server: the same but for http:// or
 * https://, and the letters' case in the host */
bool romm_same_server(const char *a, const char *b);

/* ---- signing in -------------------------------------------------------- */

typedef struct {
	char device_code[200];
	char user_code[32];
	char verify[ROMM_STR];     /* the page to approve it on, the code in it */
	int  interval, expires;    /* seconds */
} romm_pair;

enum { ROMM_PAIR_WAIT, ROMM_PAIR_SLOW, ROMM_PAIR_OK, ROMM_PAIR_DENIED,
       ROMM_PAIR_EXPIRED, ROMM_PAIR_ERROR };

/* RomM 5's pairing: 1 begun, 0 the server hasn't it (RomM 4: a pairing code
 * instead), -1 couldn't reach it (why says) */
int  romm_pair_begin(romm_conn *c, const char *device_name, romm_pair *p, char *why, size_t wn);
/* Once a poll interval: ROMM_PAIR_OK puts the token in c */
int  romm_pair_poll(romm_conn *c, const romm_pair *p, char *why, size_t wn);
/* RomM 4's: the code made in its web page */
bool romm_exchange(romm_conn *c, const char *code, char *why, size_t wn);
/* Who the token is (users/me), and this Brick registered as a device for
 * save sync if it isn't yet */
bool romm_whoami(romm_conn *c, char *why, size_t wn);
bool romm_register(romm_conn *c, const char *device_name, char *why, size_t wn);

/* ---- the library ------------------------------------------------------- */

/* Which ChaOS system (systems.cfg's tag) a RomM platform's games go on */
const char *romm_tag_for(const char *slug, const char *fs_slug);

int  romm_platforms(const romm_conn *c, romm_platform *out, int max, char *why, size_t wn);
/* A page of a platform's games, by name. *total, the platform's count, or
 * -1 when the server didn't say. ROMM_PAGE_TOO_BIG when the page was too
 * long to read whole: ask for fewer. */
#define ROMM_PAGE_TOO_BIG (-2)
int  romm_roms(const romm_conn *c, int platform_id, int offset, int limit, romm_rom *out,
               int max, int *total, char *why, size_t wn);
/* A platform's whole list, a page at a time: smaller pages when one is too
 * long to read, on to the server's end, and a page with no total taken as
 * the last only when it is short. `expect` is the platform's rom_count, for
 * the progress line; `progress` is told how many have come and returns false
 * to stop. 0 for the whole list; ROMM_LIST_PARTIAL, with `why`, for part of
 * it (or stopped: `why` untouched); -1 with `why` for none. *out is the
 * caller's to free in every case. */
#define ROMM_LIST_PARTIAL 1
int  romm_roms_all(const romm_conn *c, int platform_id, int expect, romm_rom **out, int *n,
                   bool (*progress)(void *ctx, int have, int total), void *ctx,
                   char *why, size_t wn);
/* ChaOS: how far this Brick's clock is from the RomM server's, in seconds
 * (positive: the Brick is ahead), from the Date its answer carries; 0 when
 * found, -1 when the server couldn't be asked or gave no date. Save sync
 * decides which save is newer by time, so a clock far off could keep an old
 * save over a new one. */
int  romm_clock_skew(const romm_conn *c, long *skew);
time_t romm_http_date(const char *s);

/* One plain name that stays in its folder: not empty, no '/' or '\\', no
 * leading dot, no control characters. Every name from RomM that becomes a
 * path on the card goes through this. */
bool romm_name_ok(const char *s);

/* One game by its number, with RomM's names for its console. False with
 * *http 404 when RomM has none of that number. */
bool romm_rom_get(const romm_conn *c, int rom_id, romm_rom *out, char *slug, size_t sn,
                  char *fs_slug, size_t fn, int *http, char *why, size_t wn);

/* A game's files that are the game (not its manual), in RomM's order */
int  romm_rom_files(const romm_conn *c, int rom_id, romm_file *out, int max, char *why, size_t wn);
int  romm_firmware_list(const romm_conn *c, int platform_id, romm_firmware *out, int max,
                   char *why, size_t wn);

/* Where to fetch each */
void romm_rom_url(const romm_conn *c, const romm_rom *r, char *out, size_t n);
void romm_cover_url(const romm_conn *c, const romm_rom *r, char *out, size_t n);
void romm_firmware_url(const romm_conn *c, const romm_firmware *f, char *out, size_t n);

/* ---- what came from RomM (games.tsv: id, system folder, file) ----------- */

bool romm_map_add(const char *dir, int rom_id, const char *folder, const char *file);
/* Which of a platform's games `file` (a name on the card: a file, or a
 * multi-file game's folder) is: RomM's own name for it, else the same name
 * without extension, case or punctuation when only one game has it. -1 for
 * none. For games put on the card without RomM, so their saves can sync. */
int  romm_match_file(const romm_rom *g, int n, const char *file);
/* The RomM id of a file on a shelf, 0 if it didn't come from RomM */
int  romm_map_find(const char *dir, const char *folder, const char *file);
/* games.tsv held against the server, before a sync goes by it (2.9.3-test):
 * a library set up again on RomM numbers every game anew. The old numbers were
 * kept for good, every sync failed for every game, and a number given to
 * another game would have mixed the two games' saves.
 *
 * A line whose number RomM has no game for goes, to be matched again by name
 * (romm_match_file). When the Brick isn't the device the lines were last held
 * against (another server, or never held against any; kept in games-of), each
 * number's game must also be the one here, by a name of its or by its bytes
 * (`roms`, the shelves' folder). One that can't be told to be isn't synced
 * until it is matched: a save is never sent on a guess.
 *
 * The lines taken out, 0 with none; -1 when it couldn't be told, nothing
 * changed, and the server is as it was; -3 the same where the lines aren't
 * known to be this server's: nothing may be synced by them; -4 the same, for
 * being signed out; -2 when `step` stopped it. */
typedef bool (*romm_check_fn)(void *ctx, int done, int of);
typedef bool (*romm_md5_fn)(const char *path, char *out);
int  romm_map_check(const romm_conn *c, const char *dir, const char *roms, romm_md5_fn md5,
                    romm_check_fn step, void *ctx);
typedef bool (*romm_map_fn)(int rom_id, const char *folder, const char *file, void *ctx);
void romm_map_each(const char *dir, romm_map_fn fn, void *ctx);

/* A save or a state, as the server lists it */
typedef struct {
	int    id;
	int    rom_id;
	char   file_name[ROMM_STR];  /* "Zelda.gba.1.state" */
	char   raw[ROMM_STR * 3];    /* where RomM 4.9 hands a state out, "" on newer ones */
	time_t updated;              /* the server's updated_at */
	long   size;
	bool   slot;                 /* a save in one of RomM's slots */
	bool   ours;                 /* in ROMM_SLOT, the one ChaOS syncs */
} romm_state;

/* The slot ChaOS's saves sync in: the one RomM's own clients use by default
 * (Grout, and through it spruceOS; Argosy). RomM pairs a device's save with
 * the server's by game and slot, and a save with no slot is archival, never
 * paired: ChaOS sent none until 2.8.14-test, so its saves came down from
 * other devices but never reached them (RomM 4.9.2, 5.5.2 and its master,
 * 2026-12-11, tried on a real server). */
#define ROMM_SLOT "autosave"

/* ---- saves ------------------------------------------------------------- */

typedef struct {
	int  rom_id;
	char file_name[ROMM_STR];  /* the save's own name: "Zelda.srm" */
	char md5[40];
	time_t mtime;
	long size;
} romm_local_save;

typedef struct {
	char action[12];           /* upload, download, conflict, no_op */
	int  rom_id;
	int  save_id;              /* 0 when none */
	char file_name[ROMM_STR];
	time_t updated;            /* the server's date and MD5 for it, 0 and "" */
	char md5[40];              /* when it doesn't say */
} romm_sync_op;

/* The sync's plan, for these saves: its session, and every op that asks for
 * something, in *ops (the caller's to free). RomM lists an upload for each
 * save sent and then a download for each save in a slot of the whole library:
 * 256 were read until 2.8.12-test, and the rest left out unsaid. `cut`: the
 * answer stopped short, so there was more. -1 on failure. */
int  romm_negotiate(const romm_conn *c, const romm_local_save *s, int n, int *session,
                    romm_sync_op **ops, bool *cut, char *why, size_t wn);
/* `over`: over the server's though this Brick hasn't had it (RomM refuses it
 * otherwise, `http` 409): only for one kept first. `now`: as below. */
bool romm_save_upload(const romm_conn *c, int rom_id, const char *path, bool over, romm_state *now,
                      int *http, char *why, size_t wn);
/* A save's content into `path` (through path.part) */
bool romm_save_download(const romm_conn *c, int save_id, const char *path, char *why, size_t wn);
/* Told it is here, so the next sync knows this Brick has it: once it is in
 * its place, never before (2.8.10-test) */
bool romm_save_got(const romm_conn *c, int save_id);
bool romm_sync_complete(const romm_conn *c, int session, int done, int failed);

/* ---- save states (ChaOS 2.7.3) ------------------------------------------ */

/* A game's states on the server, up to `max`; -1 on failure, an answer cut
 * short or more than `max` */
int  romm_states(const romm_conn *c, int rom_id, romm_state *out, int max, char *why, size_t wn);
/* Every state of the player's on the server in one answer, *out the caller's
 * to free; their number, or -1 as above */
int  romm_states_all(const romm_conn *c, romm_state **out, char *why, size_t wn);
/* Up as a new state (id 0) or over the server's state `id` */
/* `now`, if given: its id and time on the server from the answer itself, 0
 * where the server doesn't say */
bool romm_state_upload(const romm_conn *c, int rom_id, int id, const char *path, romm_state *now,
                       char *why, size_t wn);
/* A save's content is gone from the server (404 or 410), asked
 * after a download failed: there is nothing to keep */
bool romm_content_gone(const romm_conn *c, const char *kind, int id);
/* A game's saves on the server, up to `max`; -1 on failure, an answer cut
 * short or more than `max` */
int  romm_saves(const romm_conn *c, int rom_id, romm_state *out, int max, char *why, size_t wn);
/* The name RomM 4.9 keeps a state under (its sanitize_filename): \ / : and |
 * a hyphen, * ? " < > and + gone, no space at either end. Newer ones leave
 * the +, so a server's name is either this or the one sent. */
void romm_clean_name(const char *name, char *out, size_t n);
/* A state's content into `path`, through path.part. By its number from RomM
 * 5.0 on; 4.9 has no such address and answers 404, which until 2.9.3-test was
 * taken for a state deleted there: none ever came down, and one of another
 * device's was written over with no copy kept. */
bool romm_state_download(const romm_conn *c, const romm_state *st, const char *path, char *why, size_t wn);
/* and it is gone from the server, as romm_content_gone */
bool romm_state_gone(const romm_conn *c, const romm_state *st);

/* ---- games sent from RomM's page (Install on device, RomM 5.4) ------------
 *
 * RomM offers it for a device that says it takes them, keeps what is sent in
 * a queue, and counts a device that has asked in the last 90 s as online. The
 * Brick asks (claims), downloads and says how each went; one claimed and not
 * answered for comes again with the next claim. An older RomM takes what the
 * Brick says of itself and drops it: its answer shows nothing, and it is
 * never asked for a queue. */
typedef struct {
	char id[64];
	int  rom_id;
} romm_install;

/* The requests' addresses and bodies, for the caller to send in its own time
 * (net_request_spawn), and their answers read */
void romm_install_say_url(const romm_conn *c, char *out, size_t n);        /* PUT */
void romm_install_say_json(bool on, char *out, size_t n);
bool romm_install_said(const char *json, size_t n, bool on);               /* RomM has it so */
void romm_install_claim_url(const romm_conn *c, char *out, size_t n);      /* POST */
/* what is claimed, oldest first; -1 when it isn't a whole answer */
int  romm_install_claimed(const char *json, size_t n, romm_install *out, int max);
/* `status`: "done", "already_installed" or "failed" with `reason` */
bool romm_install_report(const romm_conn *c, const char *id, const char *status, const char *reason);

#endif
