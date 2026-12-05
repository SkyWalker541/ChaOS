/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: the state chords' part that needs no screen (2.8.5-test).
 *
 * MENU+R1 saves and MENU+L1 loads in a game, to and from one current slot:
 * the slot the in-game menu's Save and Load carousels open on, so the chords
 * and the menu always agree. MENU+Left and MENU+Right change it. Diatom says
 * which chord was pressed (HOTKEY); the slots are the launcher's, so main.c
 * answers with SAVE or LOAD and a note over the game. What is here: going
 * round the slots, saying how old a save is, and Undo Save, which keeps the
 * state a save wrote over so the in-game menu can put it back.
 *
 * SDL-free, so tools/stslot-check.c builds it alone. */
#ifndef CHAOS_STSLOT_H
#define CHAOS_STSLOT_H

#include <stdbool.h>
#include <stddef.h>
#include <time.h>

/* The slot after `cur` going `dir` (+1 or -1) among 1..slots, round at the
 * ends. Anything outside 1..slots is taken as 1. */
int st_slot_step(int cur, int dir, int slots);

/* How long ago `then` was, for the slot note: "just now", "5 min ago",
 * "2 h ago", "yesterday", "3 days ago", or a date further back ("Oct 4").
 * A time ahead of `now` (a clock set back) is "just now". */
void st_age(time_t then, time_t now, char *out, size_t n);

/* Undo Save. One slot's state and picture copied aside in `dir` before a
 * save: the files the save replaced, or nothing when the slot was empty, so
 * putting them back empties it again. Copied, never moved: the slot holds a
 * whole state at every moment, whatever is cut short. Swapping is its own undo:
 * pressed again, the save comes back. One at a time; a new save forgets the
 * last. */
typedef struct {
	char state[1024], bmp[1024];   /* the slot's files */
	char keep[1024], keep_bmp[1024];
	bool kept, kept_bmp;           /* what is in keep: the other version */
	bool live;                     /* there is something to undo */
	bool pending;                  /* a SAVE sent, its answer not yet in */
} st_undo;

/* Before a SAVE to the slot whose files are state and bmp: copy what is
 * there into dir. False if it can't be copied - the save goes on without an
 * undo then (still answered with st_save_end). */
bool st_save_begin(st_undo *u, const char *dir, const char *state, const char *bmp);
/* The SAVE's answer: SAVED makes it undoable; a failed save puts the slot
 * back as it was. */
void st_save_end(st_undo *u, bool saved);
/* Undo Save, and Undo Save again: the slot and the kept version change
 * places. False, with the slot as it was, if they couldn't. */
bool st_undo_swap(st_undo *u);
/* The game is over: the copies go, and nothing is undoable. Never touches a
 * slot. Also at a game's start, for copies a crash left. */
void st_undo_forget(st_undo *u, const char *dir);

#endif
