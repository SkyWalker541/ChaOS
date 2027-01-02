/* What the two MENU-button menus contain. See src/sys_menu.h for why this is
 * a file of its own.
 *
 * No SDL, no device reads, no forks. Everything this needs arrives in sys_ui. */
#include <stdio.h>

#include "sys_menu.h"

#include <string.h>

void sys_menu_auto_off_label(int seconds, char *out, size_t n)
{
	if (seconds <= 0)      snprintf(out, n, "never");
	else if (seconds < 60) snprintf(out, n, "%ds", seconds);
	else                   snprintf(out, n, "%dm", seconds / 60);
}

/* Three rows say the same thing when the radio is down, and they say it in
 * the value column rather than by vanishing: a row that disappears when it
 * cannot be used teaches nobody why. */
#define NEEDS_WIFI(u, on) ((on) ? NULL : (u)->wifi_asking ? "checking" : "needs Wi-Fi")

/* ChaOS: each page: its heading, the row that opens it, and how many rows it must
 * have to be one. With fewer (no Shelf Glow with Pixel Burst, say) its rows are on
 * the page above: a page is never a press in the way of a single row. */
static const struct { const char *name; pm_row opener; int least; } PAGES[MP_COUNT] = {
	[MP_MAIN]     = { "ChaOS", PM_ROWS, 0 },
	[MP_GAMES]    = { "Games", PM_ROMMGMT, 1 },
	[MP_ORGANIZE] = { "Organize Games", PM_ORGANIZE, 2 },
	[MP_LOOK]     = { "Appearance", PM_APPEARANCE, 1 },
	[MP_THEME]    = { "UI Theme & Direction", PM_THEMEPAGE, 2 },
	[MP_MENUS]    = { "Menu Color & Glass", PM_MENULOOK, 2 },
	[MP_BACKDROP] = { "Shelf Background", PM_BACKDROP, 2 },
	[MP_SHELVES]  = { "Shelves", PM_SHELVES, 1 },
	[MP_SHOWN]    = { "Show or Hide Shelves", PM_SHOWN, 2 },
	[MP_NET]      = { "Wi-Fi & Bluetooth", PM_NETPAGE, 1 },
	[MP_SYSTEM]   = { "System Settings", PM_SYSPAGE, 1 },
	[MP_SOUND]    = { "Sound", PM_SOUND, 2 },
	[MP_CLOCK]    = { "Clock & Battery", PM_CLOCKPAGE, 2 },
	[MP_STICKS]   = { "Sticks & Home Button", PM_STICKPAGE, 2 },
	[MP_TEST]     = { "Hardware Test", PM_TESTPAGE, 2 },
	[MP_HELP]     = { "Help", PM_HELP, 2 },
};

/* and each row's page; those not here are on the first */
static const menu_page HOME[PM_ROWS] = {
	[PM_SCRAPE] = MP_GAMES, [PM_ACHIEVEMENTS] = MP_GAMES, [PM_SS] = MP_GAMES, [PM_PORTS] = MP_GAMES,
	[PM_ROMM] = MP_GAMES, [PM_HOMEBREW] = MP_GAMES, [PM_SYNC] = MP_GAMES, [PM_ORGANIZE] = MP_GAMES,
	[PM_GBSORT] = MP_ORGANIZE, [PM_DISCSETS] = MP_ORGANIZE, [PM_CDCONV] = MP_ORGANIZE,
	[PM_THEMEPAGE] = MP_LOOK, [PM_MENULOOK] = MP_LOOK, [PM_BACKDROP] = MP_LOOK, [PM_CRT] = MP_LOOK,
	[PM_SHELVES] = MP_LOOK, [PM_LIGHTS] = MP_LOOK,
	[PM_THEME] = MP_THEME, [PM_DIR] = MP_THEME, [PM_SPEED] = MP_THEME,
	[PM_COLOR] = MP_MENUS, [PM_GLASS] = MP_MENUS,
	[PM_WALLPAPER] = MP_BACKDROP, [PM_GLOW] = MP_BACKDROP,
	[PM_LISTVIEW] = MP_SHELVES, [PM_SHELF_NAME] = MP_SHELVES, [PM_SHELF_COUNT] = MP_SHELVES,
	[PM_SHOWN] = MP_SHELVES, [PM_SHELF_ORDER] = MP_SHELVES, [PM_SHELF_ARRANGE] = MP_SHELVES,
	[PM_SHELF_FAV] = MP_SHOWN, [PM_RECENT] = MP_SHOWN, [PM_SHELF_MUSE] = MP_SHOWN, [PM_SHELF_LORE] = MP_SHOWN,
	[PM_WIFI] = MP_NET, [PM_BT] = MP_NET,
	[PM_SOUND] = MP_SYSTEM, [PM_CLOCKPAGE] = MP_SYSTEM, [PM_NOTICES] = MP_SYSTEM, [PM_SLEEP] = MP_SYSTEM,
	[PM_STICKPAGE] = MP_SYSTEM, [PM_TESTPAGE] = MP_SYSTEM,
	[PM_AUDIO] = MP_SOUND, [PM_CHANNELS] = MP_SOUND, [PM_TOPUSB] = MP_SOUND,
	[PM_CLOCK] = MP_CLOCK, [PM_SHOWCLOCK] = MP_CLOCK, [PM_SHOWBATT] = MP_CLOCK,
	[PM_STICKS] = MP_STICKS, [PM_HOMEKEY] = MP_STICKS,
	[PM_BTNTEST] = MP_TEST, [PM_SCRTEST] = MP_TEST,
	[PM_CONTROLS] = MP_HELP, [PM_ABOUT] = MP_HELP,
};

const char *sys_menu_page_name(menu_page p) { return PAGES[p].name; }

menu_page sys_menu_page_opened(pm_row r)
{
	for (int p = MP_MAIN + 1; p < MP_COUNT; p++) if (PAGES[p].opener == r) return (menu_page)p;
	return MP_COUNT;
}

/* Whether this device, as it is now, has the row at all. Never by a setting on the
 * row's own page: a row that came and went as another was changed made the page
 * jump, and read as being thrown out of it (the maintainer, 2027-01-02). One that
 * has nothing to do just now stays, dim, and says why */
static bool row_there(const sys_ui *u, pm_row r)
{
	menu_page p = sys_menu_page_opened(r);

	if (p != MP_COUNT) {
		int n = 0;

		for (int k = 0; k < PM_ROWS; k++) if (HOME[k] == p && row_there(u, (pm_row)k)) n++;
		return n >= PAGES[p].least;
	}
	/* Everything that needs the network, including both sign-ins: an
	 * account nobody can reach is a row that can only fail. Audio Output
	 * stays, since a cable and the speaker are still two places. */
	if (u->no_wifi && (r == PM_WIFI || r == PM_SCRAPE ||
	                   r == PM_ACHIEVEMENTS || r == PM_SS || r == PM_UPDATE ||
	                   r == PM_PORTS || r == PM_ROMM || r == PM_HOMEBREW || r == PM_SYNC))
		return false;
	/* Unless the files go over a cable, which needs no radio. */
	if (u->no_wifi && !u->cable_xfer && r == PM_XFER) return false;
	if (u->no_bt && r == PM_BT) return false;
	/* ChaOS: no ScreenScraper row until a build carries its key; Box
	 * Art uses libretro's thumbnails alone, and the menu says nothing of
	 * a service it cannot reach. */
	if (!u->ss_have && r == PM_SS) return false;
	/* ChaOS: Get PortMaster only until it is: then the Ports shelf has
	 * it, with its update and its uninstall */
	if (u->pm_have && r == PM_PORTS) return false;
	if (!u->list_view && r == PM_LISTVIEW) return false;
	if (r == PM_SHELF_NAME && !u->list_view) return false;
	if (!u->top_usb && r == PM_TOPUSB) return false;
	if (!u->glow && r == PM_GLOW) return false;
	if (!u->lights && r == PM_LIGHTS) return false;
	if (!u->sticks && r == PM_STICKS) return false;
	if (!u->home_key && r == PM_HOMEKEY) return false;
	return true;
}

int sys_menu_tortos_rows(const sys_ui *u, pm_row *out)
{
	int n = 0, r;

	for (r = 0; r < PM_ROWS; r++) {
		menu_page p = HOME[r];

		if (!row_there(u, (pm_row)r)) continue;
		while (p != MP_MAIN && !row_there(u, PAGES[p].opener)) p = HOME[PAGES[p].opener];
		if (p == u->page) out[n++] = (pm_row)r;
	}
	return n;
}

/* ChaOS: how a console's games look, which its Display page has together */
static bool sm_is_look(int r)
{
	return r == SM_DISPLAY || r == SM_SHAPE || r == SM_SHADER || r == SM_OVERLAY || r == SM_OVERSCAN;
}

int sys_menu_system_rows(const sys_ui *u, sm_row *out)
{
	int n = 0, r, k = 0, looks = 0, look_at = 0;

	for (r = 0; r < SM_ROWS; r++) {
		if (r == SM_LOOK) continue;
		if (u->no_wifi && r == SM_BOXART) continue;
		if (!u->shader && r == SM_SHADER) continue;
		if (!u->overscan && r == SM_OVERSCAN) continue;
		if (!u->shape && r == SM_SHAPE) continue;
		/* ChaOS: Overlay stays: one is drawn over PICO-8 too (res/pico8) */
		if (r == SM_STICK && !(u->native && u->sticks)) continue;
		if (u->native && (r == SM_DISPLAY || r == SM_SHAPE || r == SM_BUTTONS ||
		                  r == SM_REWIND || r == SM_PERF || r == SM_BOXART))
			continue;
		if (u->own_menu && (r == SM_DISPLAY || r == SM_SHAPE || r == SM_SHADER || r == SM_OVERLAY ||
		                    r == SM_OVERSCAN || r == SM_REWIND))
			continue;
		if (!u->ports && r == SM_LAYOUT) continue;
		if (u->ports && (r == SM_DISPLAY || r == SM_SHAPE || r == SM_SHADER || r == SM_OVERLAY ||
		                 r == SM_OVERSCAN || r == SM_REWIND || r == SM_BOXART))
			continue;
		out[n++] = (sm_row)r;
	}
	/* ChaOS: those on a page of their own where there are two or more (PICO-8 has
	 * Overlay alone, which stays), Display in their place */
	for (r = 0; r < n; r++) if (sm_is_look(out[r])) { if (!looks++) look_at = r; }
	if (looks < 2) return n;
	for (r = 0; r < n; r++) {
		if (sm_is_look(out[r]) == u->look_page) out[k++] = out[r];
		else if (!u->look_page && r == look_at) out[k++] = SM_LOOK;
	}
	return k;
}

int sys_menu_muse_rows(bool books, bool no_wifi, sm_muse_row *out)
{
	int n = 0;

	out[n++] = SMM_COUNT;
	out[n++] = SMM_SORT;
	out[n++] = SMM_LOCK;
	if (books) out[n++] = SMM_TEXT;      /* the read-along page's words */
	out[n++] = SMM_GLASS;
	out[n++] = SMM_COLORS;
	if (!books && !no_wifi) out[n++] = SMM_ART;
	out[n++] = SMM_RESCAN;
	return n;
}

int sys_menu_build(const sys_ui *u, menu_row *out, menu_bufs *b,
                   const char **heading)
{
	bool net = u->wifi == WIFI_CONNECTED;

	if (u->games) {
		snprintf(b->a, sizeof b->a, "%d", u->game_count);
		snprintf(b->b, sizeof b->b, "%s", u->sys_core ? u->sys_core : "");
		*heading = u->sys_name;
		/* A shelf of favorites gets the two rows that are true of it and
		 * nothing else - not even the enum's order, since Core sits between
		 * them and it has none. See SM_FAV_ROWS. */
		if (u->fav) {
			out[0] = (menu_row){ "Games",   b->a,                      false, .id = MENU_ID(SM_GAMES) };
			out[1] = (menu_row){ "Sort By", u->sort ? u->sort : "Name", true, .cycles = true,
			                     .hint = "The order of the games on this shelf", .id = MENU_ID(SM_SORT) };
			return SM_FAV_ROWS;
		}
		if (u->muse) {
			sm_muse_row ids[SM_MUSE_ROWS];
			int k, n = sys_menu_muse_rows(u->muse_books, u->no_wifi, ids);

			for (k = 0; k < n; k++)
				switch (ids[k]) {
				case SMM_COUNT:
					out[k] = (menu_row){ u->muse_books ? "Books" : "Albums",
					                     b->a, false };
					break;
				case SMM_SORT:
					out[k] = (menu_row){ "Sort By", u->sort ? u->sort
					                     : u->muse_books ? "Author" : "Artist", true,
					                     .cycles = true, .hint = "The order of the covers on this shelf" };
					break;
				case SMM_LOCK:
					out[k] = (menu_row){ "Lock Screen",
					                     u->muse_playing ? NULL : "while playing",
					                     u->muse_playing,
					                     .hint = "Screen off while it plays, the buttons locked" };
					break;
				case SMM_TEXT:
					out[k] = (menu_row){ "Reading Size", u->text_size ? u->text_size : "Medium",
					                     true, .cycles = true,
					                     .hint = "The read-along page's words" };
					break;
				case SMM_GLASS:
					out[k] = (menu_row){ "Glass", !u->glass ? "Off in Appearance" : u->cl_glass ? "On" : "Off",
					                     u->glass != NULL, .cycles = u->glass != NULL,
					                     .hint = "As Appearance has it, or their own Colors" };
					break;
				case SMM_COLORS:
					/* their own, once they don't wear Glass */
					out[k] = (menu_row){ "Colors", u->glass && u->cl_glass ? "Glass" : u->colors ? u->colors : "Light",
					                     !(u->glass && u->cl_glass), .cycles = !(u->glass && u->cl_glass),
					                     .hint = "The page and its words, in Muse and Lore" };
					break;
				case SMM_ART:
					out[k] = (menu_row){ "Album Art", NEEDS_WIFI(u, net), net,
					                     .hint = "Download covers for your albums" };
					break;
				case SMM_RESCAN:
					out[k] = (menu_row){ "Rescan Folder", NULL, true,
					                     .hint = "Look for music and books added to the card" };
					break;
				}
			/* each row's id is what it is (sm_muse_row): the key handler
			 * reads it rather than counting rows */
			for (k = 0; k < n; k++) out[k].id = MENU_ID(ids[k]);
			return n;
		}
		menu_row full[SM_ROWS];

		full[SM_GAMES]   = (menu_row){ "Games",         b->a,        false };
		full[SM_CORE]    = (menu_row){ "Core",          b->b,        false };
		full[SM_SORT]    = (menu_row){ "Sort By",
		                              u->sort ? u->sort : "Name", true  };
		full[SM_LOOK]    = (menu_row){ "Display", NULL, true, .opens = true,
		                              .hint = u->overscan ? "Screen fit, shader, overlay and cropped edges" : "Screen fit, shader and overlay" };
		full[SM_DISPLAY] = (menu_row){ "Display Mode",
		                              u->dmode ? u->dmode : "Integer", true };
		full[SM_SHAPE]   = (menu_row){ "Aspect Shape", u->shape ? u->shape : "TV", true, .cycles = true,
		                              .hint = "TV, or square pixels: 8:7 on most games" };
		if (u->shape_rests) { full[SM_SHAPE].value = "Aspect only"; full[SM_SHAPE].live = full[SM_SHAPE].cycles = false; }
		full[SM_SHADER]  = (menu_row){ "Shader",        u->shader,   true, !u->shader_blocked };
		full[SM_OVERLAY] = (menu_row){ "Overlay",
		                              u->overlay ? u->overlay : "None", true };
		full[SM_OVERSCAN] = (menu_row){ "Crop Overscan",
		                               u->overscan ? u->overscan : "Off", true };
		/* Button Mapping is out until there is something behind it. Diatom
		 * supplies core button labels, so the hook is real - but a dead row
		 * in a menu of live ones is a promise the launcher is not keeping,
		 * and it has sat there unwired longer than it was ever going to be
		 * worth. Put the enum entry back with it when it is built.
		 *
		 * Show went with it on 2026-09-17, and it was the weaker of the two:
		 * Button Mapping at least named something the emulator can do, where
		 * Show read "All games" because that string was written here and
		 * nothing could ever change it. Games and Core are dead rows too and
		 * they stay, because what they report is true - the shelf's count and
		 * the core that will run it. The filter Show promised is on the shelf
		 * already: Y marks a favorite and Favorites is its own shelf. */
		/* ChaOS: built at last - see src/remap.h. Rewind beside it, the
		 * other thing about how a game is played here. */
		full[SM_BUTTONS] = (menu_row){ "Controls", NULL, true, true };
		full[SM_REWIND]  = (menu_row){ "Rewind", u->rewind ? "On" : "Off", true };
		full[SM_PERF]    = (menu_row){ "Performance", u->perf ? u->perf : "Auto", true };
		full[SM_LAYOUT]  = (menu_row){ "Controls Layout", u->layout ? u->layout : "Xbox", true };
		/* Just this system. Needs the network like its counterpart in the
		 * TortOS menu, and says so rather than opening a screen that can only
		 * report the same thing. */
		full[SM_BOXART]  = (menu_row){ "Get Box Art",       NEEDS_WIFI(u, net), net, true };
		/* Live now that there is something behind it. It rescans the whole
		 * card rather than this one folder - the work is three directory reads
		 * and the shared parts (hiding a system that emptied, rebuilding
		 * Favorites) have to run anyway - but the folder you are standing in
		 * is the one you came here to refresh, so the name still describes
		 * what you asked for. */
		full[SM_RESCAN]  = (menu_row){ "Rescan Folder", NULL,        true  };
		full[SM_STICK]   = (menu_row){ "Left Stick as D-Pad", u->stick ? u->stick : "Off", true };
		full[SM_STICK].toggle = true;
		full[SM_STICK].hint = "The left stick moves PICO-8's d-pad too";
		/* ChaOS: what each row does, under the menu (menu_draw) */
		full[SM_SORT].hint    = "The order of the games on this shelf";
		full[SM_DISPLAY].hint = "How the picture fills the screen";
		full[SM_SHADER].hint  = u->shader_blocked ? "Not with a grid overlay: choose another first"
		                                          : "A screen effect, like a CRT's or a Game Boy's LCD";
		full[SM_OVERLAY].hint = u->overlay_hint ? u->overlay_hint : "A frame drawn around the picture";
		full[SM_OVERSCAN].hint = "Trim the edges an old TV hid";
		full[SM_BUTTONS].hint = u->ports ? "What ChaOS's buttons do in a port"
		                                 : "What each button does in this console's games";
		full[SM_REWIND].hint  = "Hold F1 to rewind. Costs a little speed";
		full[SM_LAYOUT].hint  = "Xbox: by position. Nintendo: A is A";
		full[SM_PERF].hint    = u->ports ? "CPU speed for ports. X on one sets its own"
		                                 : "CPU speed for these games. X on one sets its own";
		full[SM_BOXART].hint  = "Download box art for this console's games";
		full[SM_RESCAN].hint  = "Look for games added to the card";
		/* ChaOS: what left and right do (menu.h): go round the choices, or
		 * flip a switch */
		full[SM_SORT].cycles = full[SM_DISPLAY].cycles = full[SM_OVERLAY].cycles = true;
		full[SM_OVERSCAN].cycles = true;
		full[SM_PERF].cycles = true;
		full[SM_LAYOUT].cycles = true;
		/* no overlay fits this Display Mode (Stretch, say): nothing to
		 * choose, and the row says so by being dim */
		if (u->no_overlays) full[SM_OVERLAY].live = full[SM_OVERLAY].cycles = false;
		full[SM_REWIND].toggle = true;
		/* ChaOS: Shader says On or Off and opens its page, where it is
		 * switched: one place for the switch */
		full[SM_SHADER].toggle = false;
		{
			sm_row ids[SM_ROWS];
			int k, n = sys_menu_system_rows(u, ids);

			if (u->look_page) *heading = "Display";
			for (k = 0; k < n; k++) { out[k] = full[ids[k]]; out[k].id = MENU_ID(ids[k]); }
			return n;
		}
	}

	menu_row full[PM_ROWS];

	*heading = sys_menu_page_name(u->page);
	/* The network's name, not its address. A settings row should say what the
	 * setting IS; the address is a fact about the machine and lives on the
	 * About page with the other ones. */
	if (net && u->ssid && u->ssid[0])
		snprintf(b->b, sizeof b->b, "%s", u->ssid);
	else
		snprintf(b->b, sizeof b->b, "%s", u->wifi_asking ? "checking" :
		         u->wifi == WIFI_CONNECTING ? "connecting" :
		         u->wifi == WIFI_IDLE       ? "not connected" : "off");
	full[PM_WIFI]         = (menu_row){ "Wi-Fi",     b->b,      true  };
	/* ChaOS: a page of two things says nothing of either on its row - "off"
	 * there could be Wi-Fi or Bluetooth; each says its own on the page */
	full[PM_SHOWCLOCK] = (menu_row){ "Show Clock", u->show_clock ? u->show_clock : "On", true };
	full[PM_SHOWBATT]  = (menu_row){ "Show Battery", u->show_batt ? u->show_batt : "Icon", true };
	/* ChaOS: its own page (notices_screen in main.c), so its row says
	 * nothing of what is on it */
	full[PM_NOTICES]   = (menu_row){ "Notifications", NULL, true, .opens = true };
	full[PM_SHOWCLOCK].toggle = true;
	full[PM_SHOWBATT].cycles = true;
	/* ChaOS: "off" when it is, rather than "not connected", which read as
	 * on and looking (2026-11-27) */
	full[PM_BT]           = (menu_row){ "Bluetooth",
	                                   u->bt_asking ? "checking"
	                                   : u->bt_off ? (u->bt_starting ? "starting" : "off")
	                                   : u->bt_name ? u->bt_name : "not connected",
	                                   true  };
	/* Where the system's sound goes - not Diatom's, which is why the label says
	 * neither "game" nor "emulator": the audiobook and music player will read
	 * the same setting. See src/audioout.c for the rule.
	 *
	 * Auto names what it resolved to, because a row that reads only "Auto"
	 * makes the player guess which of three places they are about to hear. */
	if (u->audio_policy == AOUT_AUTO)
		snprintf(b->d, sizeof b->d, "auto (%s)", aout_dest_name(u->audio_dest));
	else
		snprintf(b->d, sizeof b->d, "%s", aout_dest_name(u->audio_dest));
	full[PM_AUDIO]        = (menu_row){ "Audio Output", b->d, true };
	/* Stereo, mono, or mono on one side, for a player who hears with one ear.
	 * On every device and with every output: the speaker makes plain mono of
	 * a side (src/audioout.h), and the row still says what was chosen. */
	full[PM_CHANNELS]     = (menu_row){ "Audio Channels",
	                                   aout_channels_name(u->audio_channels), true };
	full[PM_TOPUSB]       = (menu_row){ "Top USB-C Port", u->top_usb, true };
	full[PM_TOPUSB].toggle = true;
	/* Files onto and off the device over Wi-Fi: a small web server on the LAN
	 * that a phone or a laptop opens. Named for OTA, which is what everyone
	 * already calls this, and for the other half of the fable - the tortoise
	 * runs the system, the hare carries the files.
	 *
	 * Directly under Wi-Fi because it is useless without it, and reads as an
	 * answer to the row above rather than a separate idea.
	 *
	 * Over the USB cable, where a device does it that way, it is Down to the
	 * Wire, and the cable is always there to try. */
	full[PM_XFER]         = u->cable_xfer
	                      ? (menu_row){ XFER_NAME_CABLE, NULL, true }
	                      : (menu_row){ XFER_NAME_WIFI, NEEDS_WIFI(u, net), net };
	full[PM_STATS]        = (menu_row){ "Play Time",  NULL,      true  };
	/* On every device: the Brick takes its time from Wi-Fi, but the time zone
	 * is chosen here on both. */
	full[PM_CLOCK]        = (menu_row){ "Date & Time", u->clock,  true  };
	full[PM_SLEEP]        = (menu_row){ "Auto Power Off",  b->c,      true  };
	full[PM_STICKS]       = (menu_row){ "Stick Settings", NULL, true, true };
	full[PM_HOMEKEY]      = (menu_row){ "Home Button", u->home_key, true };
	full[PM_HOMEKEY].cycles = true;
	full[PM_HOMEKEY].hint = u->home_hint;
	full[PM_LIGHTS]       = (menu_row){ "LED Lights", u->lights, true, true };
	full[PM_BTNTEST]      = (menu_row){ "Button Test", NULL, true, true };
	full[PM_SCRTEST]      = (menu_row){ "Screen Test", NULL, true, true };
	/* Both change how the shelf looks and nothing about what is on it. They
	 * are what is left of that group: Text Size stood here until the band it
	 * offered turned out to be too narrow to matter - src/ui.c. */
	full[PM_THEME]        = (menu_row){ "UI Theme",  u->cards,     true };
	full[PM_DIR]          = (menu_row){ "UI Direction", u->cards_dir, true };
	/* ChaOS: how fast the pixel names form, for this direction alone */
	full[PM_SPEED]        = (menu_row){ "Transition Speed", u->name_speed ? u->name_speed : "Pixel themes", u->name_speed != NULL };
	full[PM_LISTVIEW]     = (menu_row){ "Game List View", u->list_view, true };
	/* ChaOS: switches - whether each shelf that isn't a console shows on
	 * the systems row (each still only while it has something on it). Off,
	 * Muse is still on SELECT, and favorites are still kept. */
	full[PM_SHELF_FAV]    = (menu_row){ "Show Favorites", u->fav_shelf, true };
	full[PM_RECENT]       = (menu_row){ "Show Recently Played", u->recent, true };
	full[PM_SHELF_MUSE]   = (menu_row){ "Show Muse", u->muse_shelf, true };
	full[PM_SHELF_LORE]   = (menu_row){ "Show Lore", u->lore_shelf, true };
	full[PM_SHELF_FAV].toggle = full[PM_RECENT].toggle = full[PM_SHELF_MUSE].toggle =
		full[PM_SHELF_LORE].toggle = true;
	/* ChaOS: the consoles' order on the systems row */
	full[PM_SHELF_ORDER]  = (menu_row){ "Shelf Order", u->shelf_order ? u->shelf_order : "Release Date", true };
	full[PM_SHELF_ORDER].cycles = true;
	full[PM_SHELF_ARRANGE] = (menu_row){ "Arrange Shelves", NULL, true, .opens = true };
	/* the shelf's name is for the cards; the List says it */
	full[PM_SHELF_NAME]   = (menu_row){ "Show Shelf Name", u->shelf_name ? u->shelf_name : "On", true, .toggle = true };
	if (u->list_view && strcmp(u->list_view, "Normal")) {
		full[PM_SHELF_NAME].value = "Cards only";
		full[PM_SHELF_NAME].live = full[PM_SHELF_NAME].toggle = false;
	}
	/* ChaOS: how many games a console has, under it (the maintainer, 2027-01-01) */
	full[PM_SHELF_COUNT]  = (menu_row){ "Show Game Count", u->shelf_count ? u->shelf_count : "On", true, .toggle = true };
	/* ChaOS: the menus' accent, beside the other two rows about the look. */
	full[PM_COLOR]        = (menu_row){ "Menu Color", u->menu_color, true };
	full[PM_GLASS]        = (menu_row){ "Menu Glass", u->glass ? u->glass : "Off", true };
	full[PM_GLOW]         = (menu_row){ "Shelf Glow", u->glow, true, .cycles = true };
	full[PM_CRT]          = (menu_row){ "UI CRT Filter", NULL, true, .opens = true };      /* its switch is on its page */
	full[PM_WALLPAPER]    = (menu_row){ "Shelf Wallpaper", u->wallpaper ? u->wallpaper : "Off", true, .opens = true };
	/* Not "Sleep". The device has no suspend and is not getting one. This
	 * powers off, and resume-into-game brings you back where you were, which
	 * is what sleep would have been for. */
	sys_menu_auto_off_label(u->auto_off, b->c, sizeof b->c);
	full[PM_SCRAPE]       = (menu_row){ "Get Box Art",   NEEDS_WIFI(u, net), net };
	full[PM_ACHIEVEMENTS] = (menu_row){ "RetroAchievements",
	                                   u->ra_in ? u->ra_name : "sign in",
	                                   true };
	/* Beside Cheevos because it is the same kind of row: an account, named by
	 * the service it belongs to, reading "sign in" until there is one. Not
	 * beside Box Art, which is a job you run rather than a thing you are.
	 *
	 * Dead when the build has no developer key, because then there is nothing
	 * to sign into - and saying so is better than a row that opens a keyboard
	 * and refuses whatever is typed into it. */
	full[PM_SS]           = (menu_row){ "ScreenScraper",   /* hidden without a key */
	                                   !u->ss_have ? "not in this build"
	                                   : u->ss_in ? u->ss_name : "sign in",
	                                   u->ss_have };
	/* What every button does, per screen. Needs nothing of the device, which
	 * is the point: it is the page you reach when the thing you have forgotten
	 * is which button opens Muse. See src/controls.h. */
	/* ChaOS: a newer ChaOS, fetched and installed over Wi-Fi (src/update.h).
	 * Live without Wi-Fi too: a download already on the card installs
	 * without it, and the screen says what it needs. */
	full[PM_PORTS]        = (menu_row){ "Get PortMaster", NEEDS_WIFI(u, net), net };
	full[PM_ROMM]         = (menu_row){ "RomM", u->romm ? u->romm : "sign in", true };
	full[PM_HOMEBREW]     = (menu_row){ "Get Homebrew", NULL, true };
	full[PM_SYNC]         = (menu_row){ "Syncthing", u->sync ? u->sync : "Off", true };
	full[PM_GBSORT]       = (menu_row){ "Sort Mono & Color Games", NULL, true };
	full[PM_DISCSETS]     = (menu_row){ "Multi-Disc Games", NULL, true };
	full[PM_CDCONV]       = (menu_row){ "Convert Discs to CHD", NULL, true };
	full[PM_UPDATE]       = (menu_row){ "Updates", u->update, true };
	/* ChaOS: a dot while one waits, unless the player turned it off */
	full[PM_UPDATE].badge = u->update_new && !(u->update_dot && !strcmp(u->update_dot, "Off"));
	full[PM_CONTROLS]     = (menu_row){ "Controls",    NULL,   true  };
	full[PM_ABOUT]        = (menu_row){ "About ChaOS", NULL,   true  };
	/* ChaOS: the rows that open a page (PAGES) */
	for (int p = MP_MAIN + 1; p < MP_COUNT; p++)
		full[PAGES[p].opener] = (menu_row){ PAGES[p].name, NULL, true, .opens = true };
	/* ChaOS: what each row does, shown under the menu while it is the one
	 * selected (menu_draw's description line) */
	full[PM_STATS].hint        = "How long you've played each game";
	full[PM_WIFI].hint         = "Join a network";
	full[PM_BT].hint           = "Pair headphones or a speaker";
	full[PM_AUDIO].hint        = "Speaker, headphones or Bluetooth";
	full[PM_CHANNELS].hint     = "Stereo, or mono for one ear";
	full[PM_TOPUSB].hint       = "Power it, for a headphone adapter in that port";
	full[PM_XFER].hint         = u->cable_xfer ? "Copy games and music over the USB cable"
	                                           : "Copy games and music from a phone or computer";
	full[PM_CLOCK].hint        = "The date, time, time zone and 12 or 24 hours";
	full[PM_NETPAGE].hint      = "Join a network, pair headphones";
	full[PM_SYSPAGE].hint      = "Sound, clock, notifications and power";
	full[PM_SHOWCLOCK].hint    = "The time at the top of the menus";
	full[PM_SHOWBATT].hint     = "The battery at the top of the menus";
	full[PM_NOTICES].hint      = "Hides a message on the shelf, not its work";
	full[PM_SLEEP].hint        = "Power off after this long with no buttons pressed";
	full[PM_STICKS].hint       = "Calibrate them, dead zones and response";
	full[PM_LIGHTS].hint       = "Colors, effects and alerts";
	full[PM_BTNTEST].hint      = "Every button and stick, shown and logged";
	full[PM_SCRTEST].hint      = "Dead pixels, light leaks, colors and motion";
	full[PM_APPEARANCE].hint   = "Theme, menus, wallpaper, shelves and lights";
	full[PM_SHELVES].hint      = "Which shelves show, their order and their games";
	full[PM_ORGANIZE].hint     = "Sort, combine or shrink the games you have";
	full[PM_THEMEPAGE].hint    = "How the shelves look and which way they move";
	full[PM_MENULOOK].hint     = "The menus' color, and see-through menus";
	full[PM_BACKDROP].hint     = "Wallpaper, and the light behind the systems";
	full[PM_SHOWN].hint        = "Favorites, Recently Played, Muse and Lore";
	full[PM_SOUND].hint        = "Where the sound goes, and stereo or mono";
	full[PM_CLOCKPAGE].hint    = "The date and time, and what the menus show";
	full[PM_STICKPAGE].hint    = "Calibrate the sticks, and what Home does";
	full[PM_TESTPAGE].hint     = "Check the buttons and the screen";
	full[PM_HELP].hint         = "What every button does, and about this ChaOS";
	full[PM_THEME].hint        = "The look of the cards on the shelf";
	full[PM_DIR].hint          = "Which way the shelves move";
	full[PM_SPEED].hint        = "How fast the pixel names come together";
	full[PM_LISTVIEW].hint     = "Cards, a list, or a list with the game's art";
	full[PM_COLOR].hint        = "The color of the menus";
	full[PM_GLASS].hint        = "See-through, as the clear handhelds were";
	full[PM_GLOW].hint         = "How bright the light behind the systems is";
	full[PM_CRT].hint          = "An old TV look for ChaOS, never as you play";
	full[PM_WALLPAPER].hint    = "A picture behind your home shelf";
	full[PM_SHELF_FAV].hint    = "Favorites on the systems row. Y still marks games";
	full[PM_RECENT].hint       = "Your last 12 games, as a shelf on the systems row";
	full[PM_SHELF_MUSE].hint   = "Muse on the systems row. SELECT always opens it";
	full[PM_SHELF_LORE].hint   = "Lore on the systems row. START always opens it";
	full[PM_SHELF_ORDER].hint  = "By release date, by name, by maker, or your own";
	full[PM_SHELF_ARRANGE].hint = "Move the consoles into your own order";
	full[PM_SHELF_COUNT].hint  = "How many games, under each console";
	full[PM_SHELF_NAME].hint   = "The console's name, briefly, on changing shelf";
	full[PM_SCRAPE].hint       = "Download box art for your games";
	full[PM_ACHIEVEMENTS].hint = "Sign in to earn achievements as you play";
	full[PM_SS].hint           = "Sign in for more box art and game info";
	full[PM_PORTS].hint        = "Add the Ports shelf: PC games rebuilt for handhelds";
	full[PM_ROMMGMT].hint      = "Box art, achievements, downloads and saves";
	full[PM_ROMM].hint         = "Your RomM server: games, saves and BIOS";
	full[PM_HOMEBREW].hint     = "Games from itch.io: free, and ones you bought";
	full[PM_SYNC].hint         = "Saves, games and BIOS on all your devices";
	full[PM_GBSORT].hint       = "Game Boy and Neo Geo Pocket, by cartridge";
	full[PM_DISCSETS].hint     = "Combine games split across discs";
	full[PM_CDCONV].hint       = "Smaller PlayStation and Dreamcast games";
	full[PM_UPDATE].hint       = "Check for a newer ChaOS and install it";
	full[PM_CONTROLS].hint     = "What every button does";
	full[PM_ABOUT].hint        = "Version, logs, test builds and this device";
	/* ChaOS: the rows A opens a screen from, marked so */
	full[PM_STATS].opens = full[PM_WIFI].opens = full[PM_BT].opens = true;
	full[PM_XFER].opens = full[PM_CLOCK].opens = full[PM_SCRAPE].opens = true;
	full[PM_ACHIEVEMENTS].opens = full[PM_SS].opens = true;
	full[PM_CONTROLS].opens = full[PM_ABOUT].opens = true;
	full[PM_UPDATE].opens = full[PM_PORTS].opens = full[PM_ROMM].opens = true;
	full[PM_SYNC].opens = full[PM_GBSORT].opens = true;
	full[PM_HOMEBREW].opens = full[PM_DISCSETS].opens = full[PM_CDCONV].opens = true;
	/* ChaOS: the rows left and right go round (menu.h, cycles) */
	full[PM_AUDIO].cycles = full[PM_CHANNELS].cycles = full[PM_SLEEP].cycles = true;
	full[PM_THEME].cycles = full[PM_DIR].cycles = true;
	full[PM_SPEED].cycles = u->name_speed != NULL;
	full[PM_LISTVIEW].cycles = full[PM_COLOR].cycles = true;
	full[PM_GLASS].cycles = true;
	{
		pm_row ids[PM_ROWS];
		int k, n = sys_menu_tortos_rows(u, ids);

		for (k = 0; k < n; k++) { out[k] = full[ids[k]]; out[k].id = MENU_ID(ids[k]); }
		return n;
	}
}
