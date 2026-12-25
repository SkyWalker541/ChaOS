/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Bluetooth screen, minus the screen.
 *
 * State and row building only. This file must never include SDL: a build
 * function has to be callable with no renderer and no device, and
 * tools/menu-check.c links it directly to prove it. The first version of this
 * screen built its rows inside main.c, which meant nothing could check them.
 *
 * The half that needs a screen - bt_screen - stays in main.c, the same split
 * wifi_menu.h describes.
 */
#ifndef TORTOS_BT_MENU_H
#define TORTOS_BT_MENU_H

#include "bt.h"
#include "menu.h"

typedef struct {
	bt_device dev[BT_MAX];
	int       n;
	int       cursor;      /* index into dev, not into the built rows */
	int       top;         /* first device shown, for a list that scrolls */
	bt_state  state;
	bool      scanning;
	bool      asking;      /* ChaOS: the state isn't in yet: "checking", no presses */
	char      note[96];    /* what just happened; empty for the key legend */
	char      vals[BT_MAX][32];
} bt_ui;

/* Rows are: the on/off toggle, the devices, a rule, then a footer. `max` is
 * the size of `out`; the device list is truncated rather than overrunning it. */
int bt_menu_build(const bt_ui *u, menu_row *out, int max, int visible);

/* The footer text for the current cursor: what just happened if anything did,
 * otherwise what the buttons do HERE. A pairs a device that is only in range
 * and connects one already bonded, and X has nothing to forget until it is -
 * so a fixed legend would be wrong two rows out of three. */
const char *bt_menu_footer(const bt_ui *u);

/* ChaOS: the cursor is a device (u->cursor, -1 for the switch), never a row.
 * What broke (the separate review, 2026-12-10): bt_screen kept a row number
 * and added the window's top to it, so past 7 devices the highlight ran onto
 * the rule, the window scrolled by itself, and A paired or connected a
 * device other than the one the player had moved to.
 *
 *   bt_menu_move    one step (-1 up, +1 down), held between the switch and
 *                   the last device, the window following it
 *   bt_menu_follow  after the list is read again: the cursor back on the
 *                   device it was on (by its address, `mac`, "" for the
 *                   switch), or held in the list when that one is gone
 *   bt_menu_row     the row of the built list the cursor is on */
void bt_menu_move(bt_ui *u, int d, int visible);
void bt_menu_follow(bt_ui *u, const char *mac, int visible);
int  bt_menu_row(const bt_ui *u);

#endif
