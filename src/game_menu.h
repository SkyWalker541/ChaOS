/* What the game info screen contains, as rows rather than as pixels.
 *
 * Split out of main.c so a check can ask what this screen says about a game
 * without a card, a renderer or a device. Nothing here may include SDL -
 * tools/menu-check.c links it without one.
 *
 * gi_gather stays in main.c, because reading a card is exactly the half that
 * does not belong here. */
#ifndef GAME_MENU_H
#define GAME_MENU_H

#include <stdbool.h>

#include "menu.h"
#include "library.h"

/* Save slots. Six the player picks from, plus the resume slot the exit funnel
 * owns - which is NAMED "auto" and is not one of the numbered ones.
 *
 * Here rather than in main.c so a check can see it. The carousel used to map
 * its Auto entry to a hardcoded 9, MinUI's number for the same idea, and when
 * the resume slot was renamed on 2026-08-27 every use of the CONSTANT was
 * updated and that literal was not. Loading Auto from the in-game menu asked
 * for a `.9.state` for ten days, and the state_rejected that came back was
 * misread as a dead emulator - which started a second one over the top of the
 * first and wedged the display. A number nothing could test. */
#define GM_SLOTS  6
#define SLOT_AUTO (GM_SLOTS + 1)

/* The carousel shows Auto first, then the numbered slots. This is the only
 * place that mapping is written down. */
static inline int gm_slot_at(int carousel_index)
{
	return carousel_index == 0 ? SLOT_AUTO : carousel_index;
}

/* Which slot the Save carousel opens on: the first EMPTY one, or the LAST slot
 * when every slot is taken.
 *
 * The menu is A to open Save and A to choose, so a double-tap used to
 * overwrite slot 1 every time - the one press people make without looking,
 * aimed at the slot most likely to hold something they wanted.
 *
 * The full case landed on the OLDEST save first, on the reasoning that least
 * recent means least wanted. That is backwards. A save is often old BECAUSE it
 * is deliberately kept - the finished playthrough, the one before a point of
 * no return, the thing you set aside and stopped touching. Recency measures
 * activity, not value, and position measures intent: people put what matters
 * in a low slot and let scratch pile up in high ones.
 *
 * The last slot is also PREDICTABLE, which the oldest never is. "When full it
 * reuses the last slot" is a rule you can learn and plan around; "it reuses
 * whichever is oldest" moves the target and can land on the one save you were
 * protecting. Slot 1 stays five presses away and never chosen by accident.
 *
 * `have` is indexed 1..GM_SLOTS; index 0 is the Auto slot and Save cannot aim
 * at it. Pure, so tools/menu-check.c can enumerate the cases. */
static inline int gm_save_slot(const bool *have)
{
	int i;

	for (i = 1; i <= GM_SLOTS; i++)
		if (!have[i]) return i;
	return GM_SLOTS;
}

#define GI_MAX 10          /* four facts at most, one action, ChaOS's Performance, its favorite note (a rule and a line) */

/* The genre line, from the scrape. Sized from the card rather than guessed:
 * measured 2026-09-17 over 1,704 rows, the whole comma-separated value has a
 * median of 15 characters, a 90th percentile of 36 and a longest of 63 - one
 * game in three carries a second genre and one in forty a third. 80 holds all
 * of them with room, which is what stops this being the row that truncates. */
#define GI_GENRE_MAX 80

/* Everything worth saying about one game, gathered once.
 *
 * Gathered rather than watched: this screen is a still. It reads the card, the
 * save directory and the achievement set when it opens, and again after an
 * action changes one of them. Polling would mean a stat storm every frame for
 * numbers that only move when the player does something. */
typedef struct {
	char  cheevos[64];
	char  year[8];         /* from the scrape, empty when it said nothing */
	char  genre[GI_GENRE_MAX];   /* the same, comma separated */
	bool  has_cheevos;     /* there is a set to open, not just a count to read */
	bool  has_art;         /* chooses the action's label; no longer a row */
	bool  is_fav;          /* ChaOS: which way the footer says Y goes */
	/* ChaOS: its Performance (cpumode.h) - its own, or "Default" for its
	 * console's - empty for no row (PICO-8, PortMaster's card) */
	char  perf[16];
	/* ChaOS: a port's Controls Layout (padlayout.h), empty for no row */
	char  layout[16];
	/* ChaOS: a port's Button Mapping (portmap.h), Default or Changed, empty
	 * for no row */
	char  keys[8];
	/* Whether this game has a row in the card's games table at all, and
	 * whether that row carries a synopsis. Two flags rather than one, because
	 * they answer different questions: a game nobody has scraped shows neither
	 * row, and a game that was scraped and came back without prose says so
	 * rather than looking unscraped. */
	bool  scraped;
	bool  has_synopsis;
} game_info;

/* `net` is whether there is a network, asked by the caller and passed in: the
 * two rows that need one say so instead of quietly doing nothing. */
int gi_rows(menu_row *out, const game_info *gi, bool net);

/* ---------- the in-game menu ---------------------------------------------- */

typedef enum {
	GM_CONTINUE, GM_SAVE, GM_LOAD,
	/* ChaOS: shown only when there is something to undo this game, by the
	 * state chords or the rows above (main.c leaves them out otherwise) */
	GM_UNDO_LOAD, GM_UNDO_SAVE,
	GM_DISC,
	/* ChaOS: three pages of it (gm_page), each in the place of its rows: one row
	 * alone is never a page, and stays where it is */
	GM_SHOTPAGE, GM_SHOT, GM_SHOTS,
	GM_LOOKPAGE, GM_DISPLAY,
	/* ChaOS: Aspect Shape, NES and SNES at Aspect alone (the caller leaves it
	 * out for the rest) */
	GM_SHAPE, GM_SHADER, GM_OVERLAY, GM_OVERSCAN,
	GM_PADPAGE, GM_BUTTONS,
	/* ChaOS: on a device with sticks (the Brick Pro), the left one as the
	 * d-pad too, for the console */
	GM_STICK,
	/* ChaOS: the DualShock's ANALOG button, pressed as the game goes on:
	 * the PlayStation on a device with sticks, with a Diatom that has it
	 * (proto=13) */
	GM_ANALOG,
	/* ChaOS: Dreamcast's (Deadcast): its own settings */
	GM_OPTIONS,
	GM_CHEATS,
	GM_CHEEVOS, GM_RESET,
	GM_QUIT,
	GM_ROWS
} gm_row;

/* ChaOS: the page a row is on; the game's menu itself has the rest */
typedef enum { GMP_MAIN, GMP_SHOTS, GMP_LOOK, GMP_PAD, GMP_COUNT } gm_page;
gm_page gm_page_opened(gm_row r);      /* by this row; GMP_COUNT, none */

/* What gm_rows gives: the rows, then a rule and a note naming the button
 * that shows the game behind the menu (controls.h, CTL_PEEK_NAME). */
#define GM_SHOWN (GM_ROWS + 2)

/* What the in-game menu needs to know, gathered by the caller. */
typedef struct {
	/* ChaOS. The shader's state, "On" or "Off", or NULL when the game's
	 * console has none: the row then says so and is passed over. The
	 * overlay's name, or NULL for none. */
	const char *shader;
	const char *overlay;
	const char *dmode;    /* ChaOS: Display Mode's label, "Integer" */
	bool no_overlays;     /* ChaOS: none fits the Display Mode: Overlay dims */
	const char *overlay_hint;   /* ChaOS: as sys_ui's */
	/* ChaOS: a grid overlay is in use, and no shader goes with it: the
	 * Shader row says so, and A on it opens nothing */
	bool shader_blocked;
	int         earned;
	int         total;    /* 0: this game has no achievement set */
	/* ChaOS: this game's screenshots (shots.h), and what Take Screenshot
	 * says just after it is chosen ("Saved"), or NULL */
	int         shots;
	const char *shot_said;
	/* ChaOS: how many of this game's cheats are on; and whether one has been
	 * on this game, which puts its achievements away until it starts again */
	int         cheats_on;
	bool        cheated;
	/* ChaOS: Crop Overscan's choice (overscan.h); the caller leaves the row
	 * out for a console with none */
	const char *overscan;
	const char *shape;    /* ChaOS: Aspect Shape's choice, "TV" or "Square Pixels" */
	/* ChaOS: the disc that is in, "Disc 1 loaded", for a game on more than one; the
	 * caller leaves the row out for the rest */
	const char *disc;
	const char *stick;    /* ChaOS: Left Stick as D-Pad, "On" or "Off" */
	/* ChaOS: Dreamcast's, whose pad has a stick and a d-pad: the row swaps
	 * the two, and on a Brick, with no stick, is the d-pad's (dpad_only) */
	bool        stick_swaps, dpad_only;
	/* ChaOS: the current state slot, 1..GM_SLOTS, shown on Save and Load
	 * (the slot MENU+R1 and MENU+L1 use); 0 shows none */
	int         slot;
} gm_ui;

/* Where the Cheevos row's text lives; the caller owns it, because a row holds
 * a pointer rather than a copy. */
typedef struct { char cheevos[24]; char shots[16]; char cheats[16]; char slot[16]; } gm_bufs;

int gm_rows(const gm_ui *u, menu_row *out, gm_bufs *b);

/* ChaOS: gm_rows' rows with those `hide` (indexed by gm_row) left out, in
 * place; returns how many are left. Rows past GM_ROWS (the rule and the
 * note) always stay. Each kept row carries its gm_row as its id, so the menu
 * acts on what a row is, never where it landed. The one way rows are left
 * out, for the menu and its screenshots alike. */
int gm_drop_hidden(menu_row *rows, int n, const bool *hide, gm_page page);

#endif
