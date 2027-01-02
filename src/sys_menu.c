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

int sys_menu_tortos_rows(const sys_ui *u, pm_row *out)
{
	int n = 0, r;

	for (r = 0; r < PM_ROWS; r++) {
		/* Everything that needs the network, including both sign-ins: an
		 * account nobody can reach is a row that can only fail. Audio Output
		 * stays, since a cable and the speaker are still two places. */
		if (u->no_wifi && (r == PM_WIFI || r == PM_SCRAPE ||
		                   r == PM_ACHIEVEMENTS || r == PM_SS || r == PM_UPDATE ||
		                   r == PM_PORTS || r == PM_ROMM || r == PM_HOMEBREW || r == PM_SYNC))
			continue;
		/* Unless the files go over a cable, which needs no radio. */
		if (u->no_wifi && !u->cable_xfer && r == PM_XFER) continue;
		if (u->no_bt && r == PM_BT) continue;
		/* ChaOS: no ScreenScraper row until a build carries its key; Box
		 * Art uses libretro's thumbnails alone, and the menu says nothing of
		 * a service it cannot reach. */
		if (!u->ss_have && r == PM_SS) continue;
		/* ChaOS: Get PortMaster only until it is: then the Ports shelf has
		 * it, with its update and its uninstall */
		if (u->pm_have && r == PM_PORTS) continue;
		/* ChaOS: only with the ChaOS pixel themes, the ones that move */
		if (!u->name_speed && r == PM_SPEED) continue;
		if (!u->list_view && r == PM_LISTVIEW) continue;
		/* ChaOS: the shelf's name is for the cards; the List says it */
		if (r == PM_SHELF_NAME && (!u->list_view || strcmp(u->list_view, "Normal"))) continue;
		if (!u->top_usb && r == PM_TOPUSB) continue;
		if (!u->glow && r == PM_GLOW) continue;
		if (!u->lights && r == PM_LIGHTS) continue;
		if (!u->sticks && r == PM_STICKS) continue;
		if (!u->home_key && r == PM_HOMEKEY) continue;
		/* ChaOS: the Wi-Fi & Bluetooth page only where there is a radio */
		if (r == PM_NETPAGE && u->no_wifi && u->no_bt) continue;
		/* The look rows live on the Appearance page, the shelf rows on Shelves, and ChaOS's RomM and
		 * Syncthing on the ROM Management page, Wi-Fi and Bluetooth on theirs
		 * and the device's own settings on System Settings; the menu has one
		 * row for each page */
		{
			bool look = r == PM_THEME || r == PM_DIR || r == PM_SPEED || r == PM_COLOR || r == PM_GLASS ||
			            r == PM_GLOW || r == PM_WALLPAPER || r == PM_CRT ||
			            r == PM_LIGHTS || r == PM_SHELVES;   /* Shelves opens from Appearance */
			bool shelf = r == PM_LISTVIEW || r == PM_SHELF_NAME || r == PM_SHELF_COUNT || r == PM_SHELF_ORDER ||
			             r == PM_SHELF_ARRANGE || r == PM_SHELF_FAV || r == PM_RECENT ||
			             r == PM_SHELF_MUSE || r == PM_SHELF_LORE;
			bool roms = r == PM_ROMM || r == PM_HOMEBREW || r == PM_SYNC || r == PM_GBSORT ||
			            r == PM_DISCSETS || r == PM_CDCONV;
			bool net  = r == PM_WIFI || r == PM_BT;
			bool sys  = r == PM_AUDIO || r == PM_CHANNELS || r == PM_TOPUSB ||
			            r == PM_CLOCK || r == PM_SHOWCLOCK || r == PM_SHOWBATT || r == PM_NOTICES ||
			            r == PM_SLEEP || r == PM_STICKS || r == PM_HOMEKEY || r == PM_BTNTEST || r == PM_SCRTEST;
			int page = look ? 1 : roms ? 2 : net ? 3 : sys ? 4 : shelf ? 5 : 0;
			/* Shelves first: it opens from Appearance, which is still open */
			int want = u->shelf_page ? 5 : u->appearance ? 1 : u->rom_page ? 2
			         : u->net_page ? 3 : u->sys_page ? 4 : 0;

			if (page != want) continue;
		}
		out[n++] = (pm_row)r;
	}
	return n;
}

int sys_menu_system_rows(const sys_ui *u, sm_row *out)
{
	int n = 0, r;

	for (r = 0; r < SM_ROWS; r++) {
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
	return n;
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
		full[SM_DISPLAY] = (menu_row){ "Display Mode",
		                              u->dmode ? u->dmode : "Integer", true };
		full[SM_SHAPE]   = (menu_row){ "Aspect Shape", u->shape ? u->shape : "TV", true, .cycles = true,
		                              .hint = "TV, or square pixels: 8:7 on most games" };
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
		full[SM_BOXART]  = (menu_row){ "Box Art",       NEEDS_WIFI(u, net), net, true };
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

			for (k = 0; k < n; k++) { out[k] = full[ids[k]]; out[k].id = MENU_ID(ids[k]); }
			return n;
		}
	}

	menu_row full[PM_ROWS];

	*heading = u->shelf_page ? "Shelves" : u->appearance ? "Appearance"
	         : u->rom_page ? "ROM Management" : u->net_page ? "Wi-Fi & Bluetooth"
	         : u->sys_page ? "System Settings" : "ChaOS";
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
	full[PM_NETPAGE] = (menu_row){ "Wi-Fi & Bluetooth", NULL, true };
	full[PM_SYSPAGE] = (menu_row){ "System Settings", NULL, true };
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
	full[PM_SLEEP]        = (menu_row){ "Auto Off",  b->c,      true  };
	full[PM_STICKS]       = (menu_row){ "Sticks", NULL, true, true };
	full[PM_HOMEKEY]      = (menu_row){ "Home Button", u->home_key, true };
	full[PM_HOMEKEY].cycles = true;
	full[PM_HOMEKEY].hint = u->home_hint;
	full[PM_LIGHTS]       = (menu_row){ "Lights", u->lights, true, true };
	full[PM_BTNTEST]      = (menu_row){ "Button Test", NULL, true, true };
	full[PM_SCRTEST]      = (menu_row){ "Screen Test", NULL, true, true };
	/* Both change how the shelf looks and nothing about what is on it. They
	 * are what is left of that group: Text Size stood here until the band it
	 * offered turned out to be too narrow to matter - src/ui.c. */
	full[PM_THEME]        = (menu_row){ "UI Theme",  u->cards,     true };
	full[PM_DIR]          = (menu_row){ "UI Direction", u->cards_dir, true };
	/* ChaOS: how fast the pixel names form, for this direction alone */
	full[PM_SPEED]        = (menu_row){ "Transition Speed", u->name_speed, true };
	full[PM_LISTVIEW]     = (menu_row){ "Game List View", u->list_view, true };
	full[PM_APPEARANCE]   = (menu_row){ "Appearance", NULL, true };
	full[PM_SHELVES]      = (menu_row){ "Shelves", NULL, true };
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
	full[PM_SHELF_NAME]   = (menu_row){ "Show Shelf Name", u->shelf_name ? u->shelf_name : "On", true, .toggle = true };
	/* ChaOS: how many games a console has, under it (the maintainer, 2027-01-01) */
	full[PM_SHELF_COUNT]  = (menu_row){ "Show Game Count", u->shelf_count ? u->shelf_count : "On", true, .toggle = true };
	/* ChaOS: the menus' accent, beside the other two rows about the look. */
	full[PM_COLOR]        = (menu_row){ "Menu Color", u->menu_color, true };
	full[PM_GLASS]        = (menu_row){ "Glass", u->glass ? u->glass : "Off", true };
	full[PM_GLOW]         = (menu_row){ "Shelf Glow", u->glow, true, .cycles = true };
	full[PM_CRT]          = (menu_row){ "UI CRT Filter", u->crt ? u->crt : "Off", true, .opens = true };
	full[PM_WALLPAPER]    = (menu_row){ "Shelf Wallpaper", u->wallpaper ? u->wallpaper : "Off", true, .opens = true };
	/* Not "Sleep". The device has no suspend and is not getting one. This
	 * powers off, and resume-into-game brings you back where you were, which
	 * is what sleep would have been for. */
	sys_menu_auto_off_label(u->auto_off, b->c, sizeof b->c);
	full[PM_SCRAPE]       = (menu_row){ "Box Art",   NEEDS_WIFI(u, net), net };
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
	full[PM_ROMMGMT]      = (menu_row){ "ROM Management", NULL, true };
	full[PM_ROMM]         = (menu_row){ "RomM", u->romm ? u->romm : "sign in", true };
	full[PM_HOMEBREW]     = (menu_row){ "Get Homebrew", NULL, true };
	full[PM_SYNC]         = (menu_row){ "Syncthing", u->sync ? u->sync : "Off", true };
	full[PM_GBSORT]       = (menu_row){ "Mono and Color Games", NULL, true };
	full[PM_DISCSETS]     = (menu_row){ "Multi-Disc Games", NULL, true };
	full[PM_CDCONV]       = (menu_row){ "Convert Discs to CHD", NULL, true };
	full[PM_UPDATE]       = (menu_row){ "Updates", u->update, true };
	/* ChaOS: a dot while one waits, unless the player turned it off */
	full[PM_UPDATE].badge = u->update_new && !(u->update_dot && !strcmp(u->update_dot, "Off"));
	full[PM_CONTROLS]     = (menu_row){ "Controls",    NULL,   true  };
	full[PM_ABOUT]        = (menu_row){ "About ChaOS", NULL,   true  };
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
	full[PM_SYSPAGE].hint      = "Sound, clock, battery and Auto Off";
	full[PM_SHOWCLOCK].hint    = "The time at the top of the menus";
	full[PM_SHOWBATT].hint     = "The battery at the top of the menus";
	full[PM_NOTICES].hint      = "Hides a message on the shelf, not its work";
	full[PM_SLEEP].hint        = "Power off after this long with no buttons pressed";
	full[PM_STICKS].hint       = "Calibrating them, and their dead zones";
	full[PM_LIGHTS].hint       = "Colors, effects and alerts";
	full[PM_BTNTEST].hint      = "Every button and stick, shown and logged";
	full[PM_SCRTEST].hint      = "Dead pixels, light leaks, colors and motion";
	full[PM_APPEARANCE].hint   = "Theme, colors, wallpaper, lights and shelves";
	full[PM_SHELVES].hint      = "Which shelves show, their order and their games";
	full[PM_THEME].hint        = "The look of the cards on the shelf";
	full[PM_DIR].hint          = "Which way the shelves move";
	full[PM_SPEED].hint        = "How fast the pixel names come together";
	full[PM_LISTVIEW].hint     = "Cards, a list, or a list with the game's art";
	full[PM_COLOR].hint        = "The color of the menus";
	full[PM_GLASS].hint        = "See-through, as the clear handhelds were";
	full[PM_GLOW].hint         = "How bright the light behind the systems is";
	full[PM_CRT].hint          = "An old TV look for ChaOS, never on your games";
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
	full[PM_ROMMGMT].hint      = "RomM, itch.io, Syncthing, and tidying games";
	full[PM_ROMM].hint         = "Your RomM server: games, saves and BIOS";
	full[PM_HOMEBREW].hint     = "Games from itch.io: free, and ones you bought";
	full[PM_SYNC].hint         = "Saves, games and BIOS on all your devices";
	full[PM_GBSORT].hint       = "Game Boy and Neo Geo Pocket, by cartridge";
	full[PM_DISCSETS].hint     = "Combine games split across discs";
	full[PM_CDCONV].hint       = "Smaller PlayStation and Dreamcast games";
	full[PM_UPDATE].hint       = "Check for a newer ChaOS and install it";
	full[PM_CONTROLS].hint     = "What every button does";
	full[PM_ABOUT].hint        = "Version, storage and this device";
	/* ChaOS: the rows A opens a screen from, marked so */
	full[PM_STATS].opens = full[PM_WIFI].opens = full[PM_BT].opens = true;
	full[PM_XFER].opens = full[PM_CLOCK].opens = full[PM_SCRAPE].opens = true;
	full[PM_ACHIEVEMENTS].opens = full[PM_SS].opens = true;
	full[PM_CONTROLS].opens = full[PM_ABOUT].opens = true;
	full[PM_UPDATE].opens = full[PM_PORTS].opens = full[PM_ROMM].opens = true;
	full[PM_ROMMGMT].opens = full[PM_SYNC].opens = full[PM_GBSORT].opens = true;
	full[PM_HOMEBREW].opens = full[PM_DISCSETS].opens = full[PM_CDCONV].opens = true;
	full[PM_APPEARANCE].opens = full[PM_SHELVES].opens = true;
	full[PM_NETPAGE].opens = full[PM_SYSPAGE].opens = true;
	/* ChaOS: the rows left and right go round (menu.h, cycles) */
	full[PM_AUDIO].cycles = full[PM_CHANNELS].cycles = full[PM_SLEEP].cycles = true;
	full[PM_THEME].cycles = full[PM_DIR].cycles = full[PM_SPEED].cycles = true;
	full[PM_LISTVIEW].cycles = full[PM_COLOR].cycles = true;
	full[PM_GLASS].cycles = true;
	{
		pm_row ids[PM_ROWS];
		int k, n = sys_menu_tortos_rows(u, ids);

		for (k = 0; k < n; k++) { out[k] = full[ids[k]]; out[k].id = MENU_ID(ids[k]); }
		return n;
	}
}
