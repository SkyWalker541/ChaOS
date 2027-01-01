/* SPDX-License-Identifier: GPL-3.0-or-later */
/* See bt_menu.h. No SDL, deliberately. */
#include "bt_menu.h"

#include <stdio.h>
#include <string.h>

const char *bt_menu_footer(const bt_ui *u)
{
	if (!u) return "";
	if (u->note[0]) return u->note;
	if (u->asking) return "Checking...";
	/* coming up at boot: a second start now would run beside it */
	if (u->state == BT_STARTING)    return "Starting...";
	/* Stopped (the stack not running) is off to a player: A starts the stack
	 * now (bluetooth_screen's bt_up), as it has since 2.7, so the footer no
	 * longer sends them to the next boot */
	if (u->state != BT_READY)       return "A: turn on";
	if (u->scanning)                return "Searching...";
	if (u->n == 0)                  return "Y: search";
	/* On the toggle row rather than a device. */
	/* Not "turn Bluetooth off": the heading and the row it is under both
	 * say Bluetooth already, and a footer repeating it is noise. */
	if (u->cursor < 0) return "A: turn off   Y: search";
	if (u->cursor >= u->n) return "Y: search";
	if (u->dev[u->cursor].connected)
		return u->dev[u->cursor].volfix ? "A: disconnect   X: forget   R1: Volume Fix (on)"
		                                : "A: disconnect   X: forget   R1: Volume Fix (off)";
	if (u->dev[u->cursor].bonded)
		return "A: connect   Y: search   X: forget";
	return "A: pair   Y: search";
}

int bt_menu_build(const bt_ui *u, menu_row *out, int max, int visible)
{
	int nrows = 0, i;

	if (!u || !out || max < 3) return 0;

	/* The toggle first, the way the Wi-Fi screen leads with its own. Without
	 * it there was no way to turn the radio off at all from the device.
	 *
	 * Stopped and powered off are both "off": the radio is on every device
	 * ChaOS runs on, and A starts the stack and powers it alike. */
	/* Starting is neither: said, with no switch, and A does nothing there
	 * (bt_screen) */
	if (u->asking)
		out[nrows++] = (menu_row){ "Bluetooth", "checking", false };
	else if (u->state == BT_STARTING)
		out[nrows++] = (menu_row){ "Bluetooth", "starting", false };
	else
		out[nrows++] = (menu_row){ "Bluetooth", u->state == BT_READY ? "on" : "off",
		                           true, .toggle = true };

	for (i = u->top; i < u->n && nrows < max - 2 && i < u->top + visible; i++)
		out[nrows++] = (menu_row){ u->dev[i].name, u->vals[i], true };

	/* A footer says something about the list rather than offering anything,
	 * so it sits under a rule - the same reason and the same shape as the key
	 * legend and the Wi-Fi screen's. */
	out[nrows++] = MENU_RULE;
	out[nrows++] = MENU_NOTE(bt_menu_footer(u));
	return nrows;
}

/* ChaOS: the window over the list, kept on the cursor and never past the end */
static void bt_menu_window(bt_ui *u, int visible)
{
	int last_top = u->n > visible ? u->n - visible : 0;

	if (visible < 1) visible = 1;
	if (u->cursor >= 0) {
		if (u->cursor < u->top) u->top = u->cursor;
		if (u->cursor >= u->top + visible) u->top = u->cursor - visible + 1;
	}
	if (u->top > last_top) u->top = last_top;
	if (u->top < 0) u->top = 0;
}

void bt_menu_move(bt_ui *u, int d, int visible)
{
	if (!u) return;
	u->cursor += d < 0 ? -1 : d > 0 ? 1 : 0;
	if (u->cursor > u->n - 1) u->cursor = u->n - 1;
	if (u->cursor < -1) u->cursor = -1;
	bt_menu_window(u, visible);
}

void bt_menu_follow(bt_ui *u, const char *mac, int visible)
{
	int i;

	if (!u) return;
	if (mac && mac[0])
		for (i = 0; i < u->n; i++)
			if (!strcmp(u->dev[i].mac, mac)) { u->cursor = i; break; }
	if (u->cursor > u->n - 1) u->cursor = u->n - 1;
	if (u->cursor < -1) u->cursor = -1;
	bt_menu_window(u, visible);
}

int bt_menu_row(const bt_ui *u)
{
	if (!u || u->cursor < 0) return 0;
	return 1 + u->cursor - u->top;
}
