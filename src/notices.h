/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: the pill at the top of the shelf, and who may use it.
 *
 * What goes on in the background says so there, small, and never in the way:
 * one at a time, on the shelf only, never over a menu or in a game. Each kind
 * can be turned off (System Settings > Notifications), and one that is up can
 * be hidden with B on the main row. Hiding is only ever of the words: the work
 * goes on. A failure has no switch: something the player asked for elsewhere
 * would just be missing, with nothing to say why.
 *
 * No SDL and no settings here, so tools/notices-check.c can ask it anything. */
#ifndef CHAOS_NOTICES_H
#define CHAOS_NOTICES_H

#include <stdbool.h>

/* In the order they win the pill when two have something to say */
typedef enum {
	NT_FAILED,        /* no switch */
	NT_FAVORITES,
	NT_UPDATE_NEW,
	NT_ROMM,
	NT_UPDATE_GET,
	NT_SYNC,
	NT_COUNT
} notice_kind;

typedef struct {
	const char *key;      /* in the settings; NULL: no switch */
	const char *label, *hint;
} notice_def;
extern const notice_def NOTICE[NT_COUNT];

void notices_allow(notice_kind k, bool on);     /* all are on to begin with */
bool notices_allowed(notice_kind k);
/* Do Not Disturb (Control Center): all of those with a switch, off for now,
 * their own switches as they were. What failed is still said. */
void notices_set_quiet(bool on);
bool notices_quiet(void);

/* Something going on: its words now, again whenever they change; NULL when it
 * is over. Hidden with B it stays hidden until it has been over for
 * NOTICE_REST_MS, so a sync that stops for breath doesn't come back. */
#define NOTICE_REST_MS 30000u
void notices_doing(notice_kind k, const char *words, unsigned now);

/* Something that happened: shown for `ms`, counted from when it is first
 * drawn, so one that came while a menu was open is not missed */
void notices_say(notice_kind k, const char *words, unsigned ms);

/* What the pill says now, or NULL; *until is when that ends by itself, 0 for
 * not by itself. Only for drawing: it starts notices_say's clock. */
const char *notices_shown(unsigned now, unsigned *until);

/* B: what the pill says is hidden. False when it said nothing. */
bool notices_hide(unsigned now);

#endif
