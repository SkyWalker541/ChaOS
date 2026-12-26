/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: Button Mapping for ports: which key of a keyboard each of the
 * Brick's buttons sends, for a port that PortMaster's button mapper
 * (gptokeyb) plays. Need For Speed II SE's own controls screen saw A, B, the
 * d-pad and the stick as the same arrows, because its list says so (the
 * maintainer, 2026-12-26).
 *
 * The port's own list of keys is only ever read. What the player chose is
 * kept in ChaOS's settings ("portmap:<file>"), handed over when that port
 * starts, and put into a copy of the list in /tmp (res/ports/bin/chaos-keys):
 * nothing in PortMaster's folder or a port's is written, so an update of
 * either changes nothing here and finds nothing changed there.
 *
 * Kept by the Brick's own buttons, as they are printed, whichever way
 * Controls Layout turns them. No SDL here, for tools/portmap-check.c. */
#ifndef CHAOS_PORTMAP_H
#define CHAOS_PORTMAP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

enum {
	PM_A, PM_B, PM_X, PM_Y, PM_L1, PM_R1, PM_L2, PM_R2, PM_L3, PM_R3, PM_SELECT, PM_START,
	PM_DPAD,                    /* up, down, left, right, four to each */
	PM_LSTICK = PM_DPAD + 4,
	PM_RSTICK = PM_LSTICK + 4,
	PM_SLOTS = PM_RSTICK + 4
};
#define PM_IS_DIR(s)   ((s) >= PM_DPAD && (s) < PM_SLOTS)
#define PM_GROUP(s)    (PM_DPAD + ((s) - PM_DPAD) / 4 * 4)   /* its first slot */

/* What a slot sends: a key (pm_key's number, 0 and up), or one of these */
enum {
	PK_OWN = -1,                /* as the port has it */
	PK_NOTHING = -2,
	PK_MOUSE = -3,              /* the pointer: all four of a group or none */
	PK_OTHER = -4,              /* the port's own, and something no key says */
	PK_UNKNOWN = -5             /* the port's own, and its list wasn't found */
};

typedef struct { int key[PM_SLOTS]; } pm_map;          /* PK_OWN: not changed */
typedef struct { int key[PM_SLOTS]; char mod[PM_SLOTS][8]; } pm_own;

/* The keyboard, as the picker draws it */
typedef struct {
	const char *name;           /* the mappers' name for it */
	const char *cap;            /* on the key */
	const char *say;            /* in a row: "Left Shift" */
	unsigned char row, units;   /* its row, and its width in quarters of a key */
} pm_keycap;
#define PM_KEY_ROWS 9
/* on the last row of the picker, after the keys */
int  pm_keys(void);
const pm_keycap *pm_key(int k);
int  pm_key_find(const char *name);             /* -1: none */
/* One step in the picker: dx or dy, wrapping. `k` may be PK_OWN or
 * PK_NOTHING, the last row's two */
int  pm_key_step(int k, int dx, int dy);
/* Where a key sits, in quarters of a key from the row's left, and its row's
 * whole width */
void pm_key_at(int k, int *row, int *x, int *units, int *row_units);

const char *pm_slot_name(int slot);             /* "A", "D-Pad Up" */
const char *pm_group_name(int slot);            /* "D-Pad" */

/* The file the port's script gives the mapper, read out of the script.
 * PL_UNKNOWN when it can't be told, or could be one of several; PL_MANY when
 * the script starts the mapper with more than one, a launcher's and its
 * game's (The Binding of Isaac's), which one set of keys can't serve: all of
 * them would get it. `two`: gptokeyb2 */
enum { PL_UNKNOWN, PL_ONE, PL_MANY };
int  pm_list_path(const char *script, const char *ports, int sticks, char *out, size_t n, bool *two);
/* What the list says, by the Brick's buttons. `path` NULL: not known */
void pm_own_read(const char *path, bool two, bool nintendo, pm_own *o);

void pm_from_spec(const char *spec, pm_map *m);
void pm_to_spec(const pm_map *m, char *out, size_t n);
bool pm_changed(const pm_map *m);

int  pm_now(const pm_map *m, const pm_own *o, int slot);      /* what it sends */
const char *pm_say(const pm_map *m, const pm_own *o, int slot, char *buf, size_t n);
const char *pm_say_own(const pm_own *o, int slot, char *buf, size_t n);
/* Another button that sends the same key, -1 for none */
int  pm_same(const pm_map *m, const pm_own *o, int slot);
void pm_set(pm_map *m, const pm_own *o, int slot, int key);

/* A pad or stick as a whole: Default, Arrows, WASD, Keypad, Mouse, Nothing,
 * or its own mix */
enum { PS_OWN, PS_ARROWS, PS_WASD, PS_KEYPAD, PS_MOUSE, PS_NOTHING, PS_SETS, PS_MIXED = PS_SETS };
int  pm_set_of(const pm_map *m, int group);
void pm_set_group(pm_map *m, int group, int set);
const char *pm_set_name(int set);
/* the row's words for a group: "Arrows", "Up, Down, W, D" */
const char *pm_say_group(const pm_map *m, const pm_own *o, int group, char *buf, size_t n);

/* The changes, a line each, by the mapper's names, for chaos-keys */
int  pm_write(const pm_map *m, bool nintendo, FILE *f);

/* The screen's rows, by what they are */
enum { PMR_FIX = PM_SLOTS, PMR_RESET, PMR_RULE, PMR_MANY, PMR_MAX = 20 };
int  pm_rows(bool sticks, bool keys, int *ids);   /* !keys: PL_MANY, Fix Double Buttons alone */

#endif
