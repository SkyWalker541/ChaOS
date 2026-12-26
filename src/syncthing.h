/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CHAOS_SYNCTHING_H
#define CHAOS_SYNCTHING_H

#include <stdbool.h>
#include <stddef.h>

/* ChaOS: Syncthing (https://syncthing.net), folders kept the same across the
 * player's devices - the Brick's saves with a PC's RetroArch, its games with
 * another Brick - over the network at home, with no server in between.
 *
 * NOT IN THE IMAGE. Syncthing is fetched when it's first turned on, from the
 * project's own GitHub release, the version and its SHA-256 pinned here, so
 * what runs is exactly what was checked. It lives in the userdata
 * (.userdata/brick/syncthing), with its keys, its config and its database,
 * so an update leaves it as it was.
 *
 * NOTHING RUNS DURING A GAME. While a game, a port or PICO-8 is up the
 * process is stopped (SIGSTOP): not slowed, stopped, using no CPU at all,
 * and it goes on (SIGCONT) when the shelf is back. What changed meanwhile is
 * picked up then - Syncthing writes into temporary files and renames them, so
 * a stop never leaves half a file under a save's name. On the shelf it runs
 * at a low priority, on two cores at most.
 *
 * ON THE BRICK, the ChaOS menu's ROM Management > Syncthing: on and off, this
 * Brick's device ID, three folders to share - Saves, Games (Roms) and BIOS -
 * each on or off, the devices paired with it and whether each is connected,
 * and a device asking to pair, accepted or ignored with a button. A folder
 * that's on is shared with every paired device; the IDs are fixed
 * (chaos-saves, chaos-roms, chaos-bios), so two Bricks share each other's
 * without anyone choosing a name.
 *
 * ELSEWHERE, Syncthing's own web page, on port 8384 of the Brick's address,
 * signed into as "chaos" with a password ChaOS makes and shows: everything
 * the Brick's screen doesn't do (ignore patterns, versioning, a folder of
 * one's own).
 *
 * PAIRING, from a computer that runs Syncthing: Add Remote Device lists the
 * Brick among the nearby devices; picked, the Brick asks, and A accepts.
 * Then the computer is offered the Brick's folders and says where each goes.
 *
 * The REST API is asked with the API key ChaOS gives Syncthing when it
 * starts (STGUIAPIKEY), sent as a bearer token to 127.0.0.1. */

#define STH_VERSION "v2.1.7"
#define STH_TARBALL "syncthing-linux-arm64-" STH_VERSION ".tar.gz"
#define STH_URL "https://github.com/syncthing/syncthing/releases/download/" STH_VERSION "/" STH_TARBALL
/* from the release's sha256sum.txt.asc, signed by the Syncthing release key */
#define STH_SHA256 "48e456690cd2b97e7d26b02b5ac35f62a3b36172267b144cfeaf02c993ab955c"
#define STH_GUI_PORT 8384
#define STH_GUI_USER "chaos"

/* ChaOS's three folders, in the order the screen lists them */
#define STH_FOLDERS 3
typedef struct {
	const char *id;      /* the same on every Brick */
	const char *label;   /* the name the other devices see */
	const char *row;     /* the Brick's own row */
	const char *sub;     /* the card's folder */
} sth_folder_def;
extern const sth_folder_def STH_FOLDER[STH_FOLDERS];

#define STH_ID_LEN 64
#define STH_NAME_LEN 64
#define STH_MAX_DEV 8

typedef struct {
	char id[STH_ID_LEN];
	char name[STH_NAME_LEN];
	bool connected;
} sth_device;

typedef struct {
	bool on;             /* in Syncthing's config */
	bool paused;
	int  percent;        /* how much of it the Brick has, 0..100 */
	char state[24];      /* "idle", "scanning", "syncing", ... */
	int  errors;
} sth_folder_state;

/* What the screen shows, from one round of the REST API */
typedef struct {
	bool ok;                         /* Syncthing answered */
	char my_id[STH_ID_LEN];
	int  ndev;                       /* paired, not this Brick */
	sth_device dev[STH_MAX_DEV];
	int  npend;                      /* asking to pair */
	sth_device pend[STH_MAX_DEV];
	sth_folder_state folder[STH_FOLDERS];
} sth_info;

/* ---- the parts that read Syncthing's answers, on their own for the check */

/* /rest/system/status: myID */
bool sth_parse_my_id(const char *json, char *out, size_t n);
/* /rest/config/devices with /rest/system/connections: the devices that
 * aren't `self`, each with its connection */
int  sth_parse_devices(const char *devices, const char *connections, const char *self,
                       sth_device *out, int max);
/* /rest/cluster/pending/devices */
int  sth_parse_pending(const char *json, sth_device *out, int max);
/* /rest/config/folders: which of ChaOS's three are there, and paused */
void sth_parse_folders(const char *json, sth_info *in);
/* /rest/db/status?folder=: its state, and how much is had */
void sth_parse_db_status(const char *json, sth_folder_state *f);

/* The folder's config, shared with every paired device (`ids`), as JSON for
 * PUT /rest/config/folders/<id> */
int  sth_folder_json(int which, const char *card, const char *const *ids, int nids,
                     char *out, size_t n);

/* "PQVYOOZ-D4QN3KW-..." to its first block, the way Syncthing shows a
 * device in short */
void sth_short_id(const char *id, char *out, size_t n);

/* ---- the process, on the device */

/* Where everything is: the userdata and the card */
void sth_init(const char *userdata, const char *card);
bool sth_installed(void);
bool sth_running(void);

/* Fetching it: begin, then step until done or failed; never waits */
typedef enum { STH_GET_DOWNLOAD, STH_GET_UNPACK, STH_GET_DONE, STH_GET_FAILED } sth_get_state;
bool sth_get_begin(void);
sth_get_state sth_get_step(void);
void sth_get_cancel(void);
long sth_get_bytes(void);
const char *sth_problem(void);

/* Started (keys and config made the first time, with the password, which
 * sth_password then answers) or stopped. Starting returns at once; the API
 * answers a few seconds later. */
bool sth_start(void);
void sth_stop(void);
const char *sth_password(void);

/* Around a game, a port or PICO-8: true stops it, false lets it go on, and
 * has it look at the saves at once: what a game wrote while it was stopped
 * was otherwise found some ten seconds later, its wait for a folder to go
 * quiet (measured, 2026-12-24), and a power off straight from a game came
 * first: the save went out at the next start. */
void sth_hold(bool hold);
/* Now and then, on the shelf: what that look left is cleared up */
void sth_tick(void);
/* Control Center's Sync Now: every folder looked through at once, rather than
 * when Syncthing next notices; what is new goes out as it finds it. False when
 * it isn't running. Never waits. */
bool sth_sync_now(void);

/* At power off: whether the saves have reached the devices that are on. Begun,
 * then stepped until it says otherwise; never waits. */
typedef enum {
	STH_SENT_WAIT,      /* some of it is still to go */
	STH_SENT_ALL,       /* every connected device has every save */
	STH_SENT_NOBODY     /* nothing to wait for: off, not shared, nobody on */
} sth_sent;
void sth_sent_begin(void);
sth_sent sth_sent_step(void);
void sth_sent_end(void);
/* /rest/db/completion?folder=&device=: that device needs nothing more, or
 * won't be having it: one that never took the folder answers for good that it
 * needs everything. One just connecting says "unknown" for a second. */
bool sth_parse_has_all(const char *json);
/* /rest/stats/device: `id` was seen no longer than `secs` before `now` */
bool sth_parse_seen(const char *json, const char *id, long long now, int secs);

/* ---- the REST API, on the device: each asks 127.0.0.1 and waits */

/* All of sth_info, started in the background; then polled until it's in */
bool sth_poll_begin(void);
bool sth_poll_step(sth_info *out);   /* true when `out` is new */

/* ---- what it is doing, for the shelf's notice (notices.h)
 *
 * Asked straight over the loopback, without curl and without waiting: one small
 * question a pass, a round every few seconds, and only what the last answers
 * leave open. Nothing is asked while it is stopped for a game. */
typedef struct {
	bool syncing;        /* files going out or coming in, for some seconds now */
	int  percent;        /* of what this sync began with, 0..99 */
	bool checking;       /* or looking through a folder, which reads the card */
} sth_doing;
bool sth_watch(sth_doing *out);      /* each pass of the shelf; true on a change */

/* Its judgement, on its own for the check: `need` bytes still to go either
 * way, `moved` bytes in and out since it started, `scanning` a folder. A sync
 * shows once it has gone on for STH_SHOW_MS, and no longer once nothing has
 * moved for STH_STILL_MS: a device that never takes a folder needs all of it
 * for good, and that isn't syncing. */
#define STH_SHOW_MS  3000
#define STH_STILL_MS 20000
typedef struct {
	long long start, active, scan, needmax, base, need, moved;
	bool begun, seen;
	int pct;
} sth_judge;
sth_doing sth_judge_step(sth_judge *j, long long now, long long need, long long moved, bool scanning);
/* /rest/events of StateChanged: which of the three are scanning after it (kept
 * in `scan`), and the last event's id, or `since` for none */
long sth_parse_states(const char *json, long since, bool scan[STH_FOLDERS]);

bool sth_set_name(const char *name);
bool sth_accept(const char *id, const char *name);
bool sth_ignore(const char *id);
bool sth_forget(const char *id);
bool sth_folder_set(int which, bool on);

#endif
