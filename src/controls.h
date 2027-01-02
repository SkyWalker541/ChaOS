/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef TORTOS_CONTROLS_H
#define TORTOS_CONTROLS_H

#include "hwtest.h"
#include "menu.h"

/* Every button, and what it does where: the one place ON THE DEVICE that says
 * so. Eric's, 2026-09-18.
 *
 * The controls that need it most are the ones no screen announces. SELECT
 * opens Muse from anywhere, the volume keys and F1/F2 work everywhere, and Y
 * sets the play mode on one Muse screen of four. Each of those is learned, or
 * read in a README that is not on the Brick. This page is where a player who
 * has only the handheld can look them up.
 *
 * THE SHELF'S PAGE FOLLOWS UI DIRECTION rather than listing all three. Which
 * axis moves and which jumps by letter IS that setting's effect, so a page
 * describing the two directions you are not in is a page to read past.
 *
 * The device is the source. The README's Controls section is a summary and
 * docs/guide.md is the long version, but this is what the hardware in the
 * player's hands says, and it is the copy that cannot be out of date by being
 * on a different device.
 *
 * Split out of main.c, the way sys_menu.c is: no SDL here, so
 * tools/controls-check.c can link it and read what these pages contain
 * without a renderer. */

/* ChaOS: MENU > Help > Controls: the device drawn with every button named, beside what
 * they do, a page per place; the row chosen lights its buttons on the picture (the
 * maintainer, 2027-01-02: for who doesn't know which button is which, and with every
 * control there is). What a game's own buttons do is on its console's own Controls
 * (ctl_console_rows below), from the in-game menu and the console's menu. */
typedef enum {
	CTL_FRONT, CTL_SIDES, CTL_ANYWHERE, CTL_MOVING, CTL_SHELF, CTL_MENUS, CTL_GAME, CTL_STATES, CTL_GAMEMENU, CTL_PORTS,
	CTL_MUSE, CTL_MUSELIST, CTL_BOOK, CTL_PAGES
} ctl_page;

/* The buttons a row's name is of, a bit for each of hwtest.h's, and one past them for
 * the mute switch, which is no button */
#define CTL_MUTE_BIT HWT_COUNT
unsigned ctl_lit(const char *label);

/* ChaOS: the button held in the in-game menu to see the game without the
 * menu, as every page and note that names it says it. The key itself is
 * PEEK_KEY in main.c, beside the code that reads it: the two change together,
 * and a remapped button would change both. */
#define CTL_PEEK_NAME "Y"

/* Which way the shelves run - UI Direction, as cards.h stores it. */
typedef enum { CTL_HORIZONTAL, CTL_VERTICAL, CTL_CUBIC } ctl_dir;

/* The longest page of Controls, which the picture's height holds, and room for a
 * console's with its footer */
#define CTL_PAGE_MOST 7
#define CTL_MAX_ROWS 10

/* What a page is called, in its footer. */
const char *ctl_page_name(ctl_page p);

/* ChaOS: every paged screen's footer - the page's name, "2 of 5", and an
 * arrow toward each side there is a page on, none past the ends. */
const char *ctl_pager(const char *name, int page, int pages);

/* ChaOS: one console's Controls ("GB Controls"). The caller fills in what
 * each of the Brick's buttons does there now, Button Mapping included (the
 * console's names, "Turbo A", "None"), and whether rewind is on. Pages of its
 * buttons that do something, then its shortcuts, each under a Button Mapping
 * row that opens that screen (the only live row). */
#define CTL_CC_BUTTONS 10
typedef struct {
	const char *button[CTL_CC_BUTTONS];   /* the Brick's: "A", "L1" */
	const char *value[CTL_CC_BUTTONS];    /* what it presses there */
	bool        rewind;
} ctl_console;

int ctl_console_pages(const ctl_console *cc);
int ctl_console_rows(const ctl_console *cc, int page, menu_row *out);
/* "GB", "SNES", "TG-16": a console in a heading */
const char *ctl_console_short(const char *tag, const char *name);
/* ChaOS: the Ports shelf's Controls page: what ChaOS's own buttons do in a
 * port, one page, nothing live. Returns the row count (at most 8). */
int ctl_ports_rows(menu_row *out);

/* One page's rows, and how many there are: a button or a few together, and what they
 * do there. Every button the device has is on some page (tools/controls-check.c). */
int ctl_rows(ctl_page p, ctl_dir dir, menu_row *out);

/* Whether brightness is FUNCTION with the volume keys, on a device with no
 * brightness keys of its own (the Pixel 2, plat_brightness_on_volume): the
 * pages then name those where the Brick's say F1/F2, and Muse's lock is
 * FUNCTION with both. The Brick's names until it is set. */
void ctl_set_fn_volume(bool on);

/* Whether the device shows the battery on lights of its own and L2+R2 flashes
 * the level there (the Pixel 2, plat_battery_lights): the shelf's page then
 * says so. Not shown until it is set. */
void ctl_set_battery_lights(bool on);
/* ChaOS: the Brick Pro's sticks: the left one moves as the pad does */
void ctl_set_sticks(bool on);
bool ctl_has_sticks(void);
/* ChaOS: and its Home button, by what it is set to (homekey.h); NULL with none */
void ctl_set_home(const char *does);

#endif
