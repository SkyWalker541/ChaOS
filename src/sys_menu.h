/* The two menus behind the MENU button, as rows rather than as pixels.
 *
 * MENU has two menus behind it, chosen by where it was pressed. From the
 * systems row it is about the firmware. From inside a system it is about THAT
 * system, because a menu that repeated the firmware's settings while a shelf
 * of NES games sat behind it would be answering a question nobody asked.
 *
 * Split out of main.c so that what these menus CONTAIN can be checked on a
 * build machine. Nothing here may include SDL: tools/menu-check.c links this
 * file without it, and that is the whole point.
 *
 * The caller reads the device and fills a sys_ui; this file turns that into
 * rows. Wi-Fi state in particular is asked for by the caller because asking
 * costs a fork - see menu_wifi in main.c - and this file must not care. */
#ifndef SYS_MENU_H
#define SYS_MENU_H

#include <stdbool.h>
#include <stddef.h>

#include "menu.h"
#include "config.h"
#include "wifi.h"
#include "audioout.h"

/* The TortOS menu, in the order it is read.
 *
 * Play Time leads because it is the only row here anyone opens twice. Wi-Fi,
 * Bluetooth and Audio Output are setup: you use them when something is wrong
 * or new, and then never again. A menu ordered by what a device needs on its
 * first day puts the thing you actually come back to five rows down. */
/* Controls and About are the two rows you only read, so they sit together at
 * the end, after everything that changes something. */
/* Date & Time is setup too, so it ends that group: on the Pixel 2, which has
 * no network to take the time from, it is the first thing to set. */
/* Audio Channels directly under Audio Output: the two together are how the
 * sound reaches you, where it goes and which ears hear what. */
typedef enum {
	PM_STATS, PM_XFER,
	/* ChaOS: Games: where they come from, their art and achievements, and keeping
	 * them and their saves the same elsewhere: RomM, a self-hosted game library
	 * (src/romm.h), Syncthing (src/syncthing.h), Get Homebrew, games from itch.io
	 * (src/itchdl.h), and Get PortMaster, until it is installed */
	PM_ROMMGMT, PM_SCRAPE, PM_ACHIEVEMENTS, PM_SS, PM_PORTS, PM_ROMM, PM_HOMEBREW, PM_SYNC,
	/* and Organize Games, what is done to those on the card (src/gbsort.h, which is
	 * Game Boy's and Neo Geo Pocket's; src/discset.h; src/cdconv.h) */
	PM_ORGANIZE, PM_GBSORT, PM_DISCSETS, PM_CDCONV,
	/* ChaOS: how ChaOS looks */
	PM_APPEARANCE,
	PM_THEMEPAGE, PM_THEME, PM_DIR, PM_SPEED,
	PM_MENULOOK, PM_COLOR, PM_GLASS,
	PM_BACKDROP, PM_WALLPAPER, PM_GLOW,      /* (wallpaper.h) */
	PM_CRT,         /* a television's screen over the launcher's (crtfilter.h) */
	/* Shelves: how a shelf of games shows, and which shelves there are, in what order */
	PM_SHELVES, PM_LISTVIEW, PM_SHELF_NAME, PM_SHELF_COUNT,
	PM_SHOWN, PM_SHELF_FAV, PM_RECENT, PM_SHELF_MUSE, PM_SHELF_LORE,
	PM_SHELF_ORDER, PM_SHELF_ARRANGE,
	PM_LIGHTS,      /* the Brick's own, a part of its look (the maintainer, 2027-01-01) */
	PM_NETPAGE, PM_WIFI, PM_BT,
	/* ChaOS: the device's own settings */
	PM_SYSPAGE,
	PM_SOUND, PM_AUDIO, PM_CHANNELS, PM_TOPUSB,
	PM_CLOCKPAGE, PM_CLOCK, PM_SHOWCLOCK, PM_SHOWBATT,
	PM_NOTICES, PM_SLEEP,
	PM_STICKPAGE, PM_STICKS, PM_HOMEKEY,      /* the Brick Pro's alone (homekey.h) */
	/* Hardware Test, on every device: every button and stick, then the screen,
	 * shown and logged, for a new device or a bug report */
	PM_TESTPAGE, PM_BTNTEST, PM_SCRTEST,
	PM_UPDATE, PM_HELP, PM_CONTROLS, PM_ABOUT, PM_ROWS
} pm_row;

/* ChaOS: the menu's pages (the maintainer, 2027-01-02: what belongs together, together,
 * and no long lists). Each row has one page (sys_menu.c, HOME), and each page but
 * the first one row that opens it. */
typedef enum {
	MP_MAIN, MP_GAMES, MP_ORGANIZE, MP_LOOK, MP_THEME, MP_MENUS, MP_BACKDROP, MP_SHELVES, MP_SHOWN,
	MP_NET, MP_SYSTEM, MP_SOUND, MP_CLOCK, MP_STICKS, MP_TEST, MP_HELP, MP_COUNT
} menu_page;
#define MENU_PAGE_MOST 8      /* rows, at most, on any of them (tools/menu-check.c) */
const char *sys_menu_page_name(menu_page p);
menu_page   sys_menu_page_opened(pm_row r);      /* by this row; MP_COUNT, none */

/* The system menu. Games and Core carry real values rather than invented ones,
 * because a placeholder that lies about the machine it is describing is worse
 * than no row. The rest name capabilities that already exist on the emulator
 * side - Diatom has per-system display modes and core-supplied button labels -
 * so these are hooks waiting to be wired, not wishes. */
typedef enum {
	SM_GAMES, SM_CORE, SM_SORT,
	/* ChaOS: how the console's games fill the screen (Integer, Aspect or
	 * Stretch), its shader, which opens its settings, and its overlay.
	 * Shader is left out for a console with no shader made for it. */
	SM_LOOK,        /* and the page they are on (sys_menu_system_rows) */
	SM_DISPLAY,
	/* ChaOS: Aspect Shape, a TV's or square pixels: NES and SNES at Aspect
	 * alone (main.c, shape_shown) */
	SM_SHAPE,
	SM_SHADER, SM_OVERLAY,
	/* ChaOS: Crop Overscan (overscan.h), only where the emulator can */
	SM_OVERSCAN,
	/* ChaOS: what each of the Brick's buttons presses (src/remap.h), and
	 * whether F1 can step the game back */
	SM_BUTTONS, SM_REWIND,
	/* ChaOS: Performance, how fast the CPU runs for this console's games, or
	 * for ports (src/cpumode.h); not PICO-8's, which runs on its own */
	SM_PERF,
	SM_BOXART, SM_RESCAN,
	/* ChaOS: Ports only, how SDL's a/b/x/y sit on the Brick's buttons: Xbox
	 * (by position, PortMaster's own way) or Nintendo (A is A), spruceOS's
	 * Controller Mode (src/padlayout.h). Last, so that leaving it out of a
	 * console's menu moves no row */
	SM_LAYOUT,
	/* ChaOS: PICO-8's on the Brick Pro: the left stick as its d-pad, off to
	 * begin with as every console's (stickdpad.<tag>, main.c); a console's
	 * is in its game's menu, PICO-8 having none of ChaOS's. Last, as
	 * Controls Layout is, so leaving it out moves no row */
	SM_STICK,
	SM_ROWS
} sm_row;

/* What the Favorites shelf's menu is, which is two of those rows.
 *
 * Favorites is not a system: build_favorites_shelf memsets one and fills in a
 * name, a tag, a card and an accent, leaving no core, no folder and no
 * extensions. Four of the six rows have nothing to work with - Core is blank,
 * Box Art and Rescan have no folder to scrape or sweep, and Display Mode is
 * worse than blank, because launch() resolves a game's CORE through its owner
 * and its display mode through the shelf it was started from. Setting one here
 * would give a game a different aspect depending on which shelf launched it.
 *
 * Games and Sort By are both true of a shelf of favorites, so those are what
 * it gets. Eric's call, 2026-09-17. */
#define SM_FAV_ROWS 2

/* What Muse's shelf menu is: how many albums, Sort By - by artist or by
 * album, its own two orders, where a console's shelf has four - Lock Screen,
 * Album Art to fetch covers for the albums that have none or only a small one,
 * and Rescan Folder for music copied onto the card while the device was on. Muse has no core, no ROM folder
 * and no display mode. Album order was Eric's, 2026-09-19.
 *
 * Lore's card is the books (Eric, 2026-11-12), and its menu is these rows for
 * books: the count is Books, Sort By is by author or title, and Album Art is
 * not there, since MusicBrainz knows records. The Show row that turned one
 * shelf between the two kinds went with it. So the rows move, and which one is
 * where is sys_menu_muse_rows's to say.
 *
 * Lock Screen is the pocket lock, the way to find it without knowing
 * F1+F2 held: live while music plays, and saying so when it does not. */
/* ChaOS: Style (Classic or Shelf) went 2026-12-19: Classic is Muse's and
 * Lore's one look. Reading Size is Lore's alone. */
typedef enum { SMM_COUNT, SMM_SORT, SMM_LOCK, SMM_ART, SMM_RESCAN,
               SMM_TEXT /* ChaOS: Lore's Reading Size, books only */,
               SMM_COLORS /* ChaOS: Colors, Muse's and Lore's together */,
               SMM_GLASS  /* and whether they wear Appearance's Glass */ } sm_muse_row;
#define SM_MUSE_ROWS 7

/* Muse's rows in order, for Lore's books or Muse's music. Returns how many.
 * The build and the key handler both ask this, so the two cannot disagree
 * about what row 2 is. */
int sys_menu_muse_rows(bool books, bool no_wifi, sm_muse_row *out);

#define MENU_MAX_ROWS 62

/* The array every caller declares must hold every row a build can produce, and
 * on 2026-09-16 it stopped: PM_ROWS went to 13 against a cap of 12 when the
 * ScreenScraper row landed, so sys_menu_build wrote one past the end of the
 * caller's stack array. The launcher aborted on its first frame and
 * tools/menu-check.c passed, because it overflows identically and nothing
 * there was watching that memory.
 *
 * A number that has to be kept in step with an enum, by hand, in another file.
 * Now it is the compiler's job.
 *
 * _Static_assert and not #if: PM_ROWS is an enum constant, and the
 * preprocessor reads an identifier it does not know as 0 - so `#if
 * MENU_MAX_ROWS < PM_ROWS` is `13 < 0`, false forever, a guard that compiles
 * and protects nothing. Written that way first, and only caught by putting the
 * cap back to 12 and watching the build succeed. */
_Static_assert(MENU_MAX_ROWS >= PM_ROWS, "MENU_MAX_ROWS < PM_ROWS");
_Static_assert(MENU_MAX_ROWS >= SM_ROWS, "MENU_MAX_ROWS < SM_ROWS");

/* The file server's two names, one per way the files travel: over the air,
 * Over The Hare; over the USB cable (the GKD Pixel 2), Down To The Wire.
 * Eric's, 2026-10-05. Only what people see takes the cable name; the code
 * and the server stay the hare's, one for both. */
/* ChaOS: one name, over Wi-Fi and over the cable alike. */
#define XFER_NAME_WIFI  "ChaOS Transfer"
#define XFER_NAME_CABLE "ChaOS Wire"

/* Where the built rows' text lives. A row holds pointers, not copies, so the
 * strings a build formats have to outlive the build; the caller owns this and
 * keeps it alive as long as it keeps the rows. */
typedef struct { char a[24], b[CFG_STR], c[16], d[40]; } menu_bufs;

/* Everything either menu needs to know about the device, gathered by the
 * caller. A struct rather than a dozen arguments so that adding a fact to a
 * row does not change every call site, and so a check can state a device's
 * whole situation in one initializer. */
typedef struct {
	bool games;              /* the system menu, rather than TortOS's own */
	bool fav;                /* and that shelf is Favorites; see SM_FAV_ROWS */
	bool muse;               /* or Muse's or Lore's; see SM_MUSE_ROWS */
	bool muse_books;         /* and it is Lore's, the books */
	bool muse_playing;       /* and music is playing, so it can lock */
	const char *colors;      /* ChaOS: Muse's and Lore's Colors, by name; NULL is Light */
	const char *text_size;   /* ChaOS: Lore's read-along words, "Small", "Medium", "Large" */

	/* What the device HAS, rather than what state it is in. A radio that is
	 * merely off keeps its rows, saying "needs Wi-Fi", because turning it on
	 * is the fix; a device with no radio at all loses them, because nothing
	 * is. False means present, so a caller or a check that says nothing about
	 * it gets the Brick. */
	bool        no_wifi;
	bool        sticks;      /* ChaOS: the device has sticks (the Brick Pro) */
	const char *stick;       /* ChaOS: PICO-8's Left Stick as D-Pad, "On" or "Off" */
	bool        no_bt;
	/* Files move over the USB cable rather than Wi-Fi (plat_cable_link), so
	 * the transfer row stays without a radio, under its cable name. */
	bool        cable_xfer;

	wifi_state  wifi;        /* already cached by the caller; see menu_wifi */
	bool        wifi_asking; /* ChaOS: no answer yet: "checking", not "off" */
	const char *ssid;        /* the network's name when connected, else NULL */

	/* The TortOS menu */
	bool        ra_in;
	const char *ra_name;     /* only read when ra_in */
	/* The ScreenScraper account, which needs one more fact than the
	 * RetroAchievements one: whether this build can reach them at all. The
	 * developer key comes from the environment at build time and a build
	 * without it cannot sign anybody in, so the row has three states rather
	 * than two - see src/ss.h. */
	bool        ss_have;     /* this build carries a developer key */
	bool        pm_have;     /* ChaOS: PortMaster is installed (Get PortMaster goes) */
	const char *romm;        /* ChaOS: RomM's row's value: who, or "sign in" */
	bool        ss_in;
	const char *ss_name;     /* only read when ss_in */
	const char *cards;       /* the showing card set's name, from CARD_SETS */
	const char *cards_dir;   /* which way the shelves run, from CARD_DIRS */
	/* ChaOS Pixel Names' Transition Speed for that direction; NULL for no
	 * row, with any other theme */
	const char *name_speed;
	/* ChaOS: Game List View, Normal or List; NULL for no row (Cubic, which
	 * never opens a list) */
	const char *list_view;
	/* ChaOS: the shelves that aren't consoles, each "On" or "Off" on the
	 * systems row (Appearance); Muse still opens on SELECT when it's off,
	 * and Lore on START */
	const char *fav_shelf;
	const char *recent;
	const char *muse_shelf;
	const char *lore_shelf;
	const char *shelf_order;   /* ChaOS: Shelf Order's value */
	const char *shelf_name;    /* ChaOS: Show Shelf Name, "On" or "Off" */
	const char *shelf_count;   /* ChaOS: Show Game Count, "On" or "Off" */
	const char *lights;      /* ChaOS: Lights, "On" or "Off"; NULL where there are none */
	const char *top_usb;     /* ChaOS: Top USB-C Port, "On" or "Off"; NULL where there is none */
	menu_page   page;          /* ChaOS: which of the menu's pages is built */
	bool        look_page;     /* ChaOS: and of a console's menu, its Display page */
	const char *show_clock;  /* ChaOS: the status line's clock, "On" or "Off" */
	const char *show_batt;   /* ChaOS: its battery, "Icon", "Percent", "Both", "Off" */
	bool        update_new;  /* ChaOS: an update is waiting: a dot on Updates */
	const char *update_dot;  /* ChaOS: whether that dot is wanted, "On" or "Off" */
	const char *sync;        /* ChaOS: Syncthing's state, sync_row_value */
	const char *glass;       /* ChaOS: Glass, its plastic (glass.h); NULL on Muse's menu while it is off */
	const char *glow;        /* ChaOS: Glow, "70%" or "Off"; NULL where the theme has none */
	const char *wallpaper;   /* ChaOS: Wallpaper, "On" or "Off" */
	bool        cl_glass;    /* ChaOS: Muse and Lore wear it too */
	const char *home_key, *home_hint;      /* ChaOS: the Brick Pro's Home button; NULL with none */
	const char *menu_color;  /* ChaOS: the menus' accent's name, from theme.h */
	const char *update;      /* ChaOS: Updates' value, upd_row_value */
	bool        rewind;      /* ChaOS: this console keeps states to rewind to */
	const char *perf;        /* ChaOS: its Performance (cpumode.h); NULL reads Auto */
	const char *layout;      /* ChaOS: Ports' Controls Layout (padlayout.h); NULL reads Xbox */
	const char *overscan;    /* ChaOS: Crop Overscan's choice, NULL for no row */
	const char *shape;       /* ChaOS: Aspect Shape's, NULL for no row */
	bool        shape_rests; /* ChaOS: and only Aspect uses it, which Display Mode isn't at */
	/* ChaOS: a shelf whose games run outside the emulator (PICO-8): none
	 * of its rows about the picture (but Overlay), the buttons, rewind or
	 * box art */
	bool        native;
	/* ChaOS: Dreamcast (dreamcast.h): its emulator is a program of its own
	 * (Deadcast), which draws the picture its own way: none of the rows
	 * about it, and no Rewind */
	bool        own_menu;
	/* ChaOS: the Ports shelf: a port is its own program too, so none of
	 * the emulator's rows (picture, Rewind, Box Art); its Controls is the
	 * page of what ChaOS's buttons do in a port (controls.h ctl_ports_rows),
	 * not a console's mapping, which a port never reads (Aquilus, 2.7.9) */
	bool        ports;
	int         auto_off;    /* seconds, 0 for off */
	const char *clock;       /* the local date and time, "Oct 3, 6:12 AM" */
	/* Where sound goes: the policy the player set, and where it actually ends
	 * up under that policy. Both, because the row has to name a place - "Auto"
	 * on its own is a rule, not somewhere you can hear. */
	aout_policy audio_policy;
	aout_dest   audio_dest;
	/* Which ears hear what, as chosen. The row names the choice, not what a
	 * speaker makes of it: "mono left" stays mono left with the cable out. */
	aout_channels audio_channels;

	/* Bluetooth: the name of the connected headset, or NULL. The row used to
	 * read "not yet" and be dead, which was true of the pairing screen and
	 * false of the feature - game audio has gone to a headset since
	 * 2026-09-03. */
	const char *bt_name;
	bool        bt_off;     /* ChaOS: Bluetooth off (bt_status not READY) */
	bool        bt_starting; /* ChaOS: and on its way up (BT_STARTING) */
	bool        bt_asking;  /* ChaOS: no answer yet */

	/* The system menu */
	const char *sys_name;
	const char *sys_core;
	int         game_count;
	/* ChaOS. The shader's state, "On" or "Off", or NULL for a console with
	 * no shader made for it, which then has no Shader row. The overlay's
	 * name, or NULL for none. */
	const char *shader;
	const char *overlay;
	const char *dmode;      /* ChaOS: Display Mode's label, "Integer" */
	bool no_overlays;       /* ChaOS: none fits the Display Mode: Overlay dims */
	/* ChaOS: said under the Overlay row in place of its own hint, or NULL:
	 * why the overlay chosen isn't drawn (a grid with PT on) */
	const char *overlay_hint;
	/* ChaOS: a grid overlay is in use, and no shader goes with it: the
	 * Shader row says so, and A on it opens nothing */
	bool shader_blocked;
	/* The label of the shelf's sort order. A label rather than an index: this
	 * file must not know the table, or a check that links it would have to
	 * link the table too. */
	const char *sort;
} sys_ui;

/* The TortOS menu's rows and the system menu's, in order, for what the device
 * has - see no_wifi in sys_ui. Return how many. The build and the key handler
 * both ask, so the two cannot disagree about what row 3 is, the same reason
 * sys_menu_muse_rows exists. */
int sys_menu_tortos_rows(const sys_ui *u, pm_row *out);
int sys_menu_system_rows(const sys_ui *u, sm_row *out);

/* Seconds to the label a row shows. Pure, and here rather than in main.c so
 * the check can hold it to "never", "30s" and "2m" without a device. */
void sys_menu_auto_off_label(int seconds, char *out, size_t n);

/* Build whichever menu u->games calls for. Returns the row count, so the input
 * loop never needs to know which of the two it is driving. */
int sys_menu_build(const sys_ui *u, menu_row *out, menu_bufs *b,
                   const char **heading);

#endif
