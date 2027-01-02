/* What does a menu contain, for a given state?
 *
 * This check is the point of the menu design. A screen's build function takes
 * state and produces rows, touching no renderer and no device, so the answer
 * can be had here rather than by looking at a handheld. Every menu defect this
 * project has had was some form of "nobody noticed the list was wrong", and
 * every one of them needed a device to see.
 *
 * If this file ever needs SDL to link, the menu design has failed. Do not add
 * it - reopen the design instead.
 */
#include "../src/portkeys.h"
#include "../src/wifi_menu.h"
#include "../src/sys_menu.h"
#include "../src/cards.h"
#include "../src/game_menu.h"
#include "../src/controls.h"
#include "../src/look.h"
#include "../src/theme.h"

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <stdbool.h>
#include <string.h>

static int fails;

/* Every row a key can land on says what it is (menu_row.id), and no two say
 * the same, in every state each menu is built in below: the keys act on the
 * id, never on the row's place, which a row shown only sometimes moved (the
 * regression of 0.10.2 and 2.7.0). Each builder is wrapped to check it. */
static void ids_ck(const menu_row *r, int n, const char *where)
{
	int i, j;

	for (i = 0; i < n; i++) {
		if (!r[i].label || ROW_IS_NOTE(r[i])) continue;
		if (!r[i].id) { printf("  FAIL %s: \"%s\" has no id\n", where, r[i].label); fails++; }
		for (j = 0; j < i; j++)
			if (r[j].id && r[j].id == r[i].id) {
				printf("  FAIL %s: \"%s\" and \"%s\" share an id\n", where, r[j].label, r[i].label);
				fails++;
			}
	}
}

static int sys_menu_build_ck(const sys_ui *u, menu_row *out, menu_bufs *b, const char **heading)
{
	int n = sys_menu_build(u, out, b, heading);
	ids_ck(out, n, "system menu");
	return n;
}

static int wifi_build_ck(void *ctx, menu_row *rows, int max, const char **heading)
{
	int n = wifi_build(ctx, rows, max, heading);
	ids_ck(rows, n, "Wi-Fi");
	return n;
}

static int gm_rows_ck(const gm_ui *u, menu_row *out, gm_bufs *b)
{
	int n = gm_rows(u, out, b);
	ids_ck(out, n, "in-game menu");
	return n;
}
#define sys_menu_build sys_menu_build_ck
#define wifi_build wifi_build_ck
#define gm_rows gm_rows_ck

static void ck(int cond, const char *what)
{
	if (!cond) { printf("  FAIL %s\n", what); fails++; }
}

/* A console's menu's row, by what it is */
static const menu_row *sm_at(const menu_row *rows, int n, sm_row id)
{
	static const menu_row none = { "", "", false };

	for (int i = 0; i < n; i++) if (rows[i].id == MENU_ID(id)) return &rows[i];
	return &none;
}

/* Fix Double Buttons: offered by what a port's script does, and on by itself
 * for the one port known to need it (2026-12-26) */
static void portkeys_one(const char *text, bool mapper, bool known, const char *what)
{
	char p[] = "/tmp/chaos-portkeys-XXXXXX";
	/* as every port's script does but a few (mod_ChaOS.txt) */
	static const char mod[] = "[ -f \"${controlfolder}/mod_${CFW_NAME}.txt\" ] && source \"${controlfolder}/mod_${CFW_NAME}.txt\"\n";
	int fd = mkstemp(p);
	bool m, k;

	if (fd < 0 || (what[0] != '!' && write(fd, mod, sizeof mod - 1) < 0) ||
	    write(fd, text, strlen(text)) != (ssize_t)strlen(text)) { ck(0, "a script to read"); return; }
	close(fd);
	portkeys_read(p, &m, &k);
	unlink(p);
	ck(m == mapper && k == known, what);
}

static void portkeys_ck(void)
{
	bool m, k;

	printf("Fix Double Buttons, by the port's script:\n");
	portkeys_one("GAMEDIR=/$directory/ports/nfs2se\n$GPTOKEYB \"nfs2se\" -c \"./nfs2se.gptk\" &\n", true, true, "Need For Speed II SE: on by itself");
	portkeys_one("GAMEDIR=\"/$directory/ports/nfs2se\"\n${GPTOKEYB} x -c y\n", true, true, "written another way");
	portkeys_one("GAMEDIR=/$directory/ports/nfs2se2\n$GPTOKEYB2 x -c y\n", true, false, "a port of a longer name isn't it");
	portkeys_one("GAMEDIR=/$directory/ports/am2r\n\t$GPTOKEYB x -c y\n", true, false, "another port: offered, off");
	portkeys_one("GAMEDIR=/$directory/ports/xash\n$GPTOKEYB \"xash3d\" &\n", false, false, "one that has it only to quit by: not offered");
	portkeys_one("GAMEDIR=/$directory/ports/nfs2se\n# $GPTOKEYB x -c y\n", false, false, "no mapper started: nothing to fix");
	portkeys_one("GAMEDIR=/$directory/ports/a\n$GPTOKEYB \"a#b\" & #-c a.gptk\n", false, false, "a -c in the comment at a line's end is none");
	portkeys_one("GAMEDIR=/$directory/ports/a\n$GPTOKEYB \"a #b\" -c a.gptk &\n", true, false, "a # in quotes is no comment");
	portkeys_one("GAMEDIR=/$directory/ports/nfs2se\n$GPTOKEYB x -c y\n", false, false, "!a script that never reads mod_ChaOS.txt can't be reached");
	{
		char big[2200];

		memset(big, 'x', sizeof big);
		big[0] = '#';
		snprintf(big + 1020, sizeof big - 1020, "$GPTOKEYB x -c y\n");
		portkeys_one(big, false, false, "a long comment's end is still the comment");
		big[0] = 'x';
		portkeys_one(big, true, false, "and a long line is read whole");
	}
	portkeys_read("/nonexistent/port.sh", &m, &k);
	ck(!m && !k, "no script");
}

static int live_count(const menu_row *r, int n)
{
	int i, k = 0;
	for (i = 0; i < n; i++) if (r[i].live) k++;
	return k;
}

static int rule_at(const menu_row *r, int n)
{
	int i;
	for (i = 0; i < n; i++) if (!r[i].label) return i;
	return -1;
}

/* Every screen must be able to say "nothing here" without offering a row that
 * does nothing when pressed. The radio-off case is the one that used to draw a
 * selectable placeholder. */
static void off_state(void)
{
	wifi_ui w;
	menu_row rows[64];
	const char *heading;
	int n;

	memset(&w, 0, sizeof w);
	w.on = false;
	n = wifi_build(&w, rows, 64, &heading);

	printf("radio off:\n");
	ck(heading && !strcmp(heading, "Wi-Fi"), "the screen names itself");
	ck(n == 3, "switch, rule, note");
	ck(rows[0].live, "the switch is live");
	ck(!strcmp(rows[0].label, "Wi-Fi"), "row 0 is the switch");
	ck(!strcmp(rows[0].value, "off"), "the switch reads off");
	ck(rule_at(rows, n) == 1, "the rule separates the footer");
	ck(ROW_IS_NOTE(rows[2]), "the footer is a note");
	ck(!rows[2].live, "the footer is not selectable");
	ck(live_count(rows, n) == 1, "only the switch can be chosen");
}

/* The state the async scan produces on entry: saved networks up immediately,
 * the footer saying what is happening, nothing claiming a signal it has not
 * measured. */
static void scanning_state(void)
{
	wifi_ui w;
	menu_row rows[64];
	const char *heading;
	int n;

	memset(&w, 0, sizeof w);
	w.on = true;
	w.scanning = true;
	w.scanned = false;
	w.n = 2;
	snprintf(w.nets[0].ssid, sizeof w.nets[0].ssid, "ReinFi");
	w.nets[0].known = true;
	snprintf(w.nets[1].ssid, sizeof w.nets[1].ssid, "Transport");
	w.nets[1].known = true;
	wifi_label(&w);
	n = wifi_build(&w, rows, 64, &heading);

	printf("scanning, two saved networks:\n");
	ck(n == 5, "switch, two networks, rule, note");
	ck(live_count(rows, n) == 3, "switch and both networks are choosable");
	ck(!strcmp(rows[1].label, "ReinFi"), "the first saved network is listed");
	ck(!strcmp(rows[1].value, "saved"), "no signal word before the scan lands");
	ck(rule_at(rows, n) == 3, "rule after the networks");
	ck(!strcmp(rows[4].label, "Scanning..."), "footer says what is happening");
	ck(ROW_IS_NOTE(rows[4]), "the progress line is a note");
}

/* After results land the footer becomes the key legend, and the legend only
 * offers forget when there is something to forget. */
static void scanned_state(void)
{
	wifi_ui w;
	menu_row rows[64];
	const char *heading;
	int n;

	memset(&w, 0, sizeof w);
	w.on = true;
	w.scanned = true;
	w.n = 1;
	snprintf(w.nets[0].ssid, sizeof w.nets[0].ssid, "Cafe");
	w.nets[0].known = false;
	w.nets[0].secured = true;
	w.nets[0].signal = -55;
	wifi_label(&w);
	n = wifi_build(&w, rows, 64, &heading);

	printf("scan done, one unsaved network:\n");
	ck(n == 4, "switch, network, rule, note");
	ck(!strcmp(rows[1].value, "strong"), "-55 dBm reads as strong");
	ck(!strcmp(rows[3].label, "Y: rescan"), "no forget offered with nothing saved");

	w.nets[0].known = true;
	wifi_label(&w);
	n = wifi_build(&w, rows, 64, &heading);
	ck(!strcmp(rows[3].label, "Y: rescan   X: forget"), "forget offered once saved");
	ck(!strcmp(rows[1].value, "strong - saved"), "a saved network in range shows both");
}

/* The bands are a judgment on a measured number and the boundary is not
 * validated. Pinned here so it cannot move by accident. */
static void strength_words(void)
{
	printf("signal words:\n");
	ck(!strcmp(wifi_strength(-40), "strong"), "-40 strong");
	ck(!strcmp(wifi_strength(-60), "strong"), "-60 is the strong boundary");
	ck(!strcmp(wifi_strength(-61), "good"),   "-61 good");
	ck(!strcmp(wifi_strength(-72), "good"),   "-72 is the good boundary");
	ck(!strcmp(wifi_strength(-73), "weak"),   "-73 weak, the measured cliff");
}

/* A build must never write past what it was given. */
static void respects_max(void)
{
	wifi_ui w;
	menu_row rows[4];
	const char *heading;
	int n, i;

	memset(&w, 0, sizeof w);
	w.on = true;
	w.scanned = true;
	w.n = WIFI_MAX_NETS;
	for (i = 0; i < WIFI_MAX_NETS; i++)
		snprintf(w.nets[i].ssid, sizeof w.nets[i].ssid, "net%d", i);
	wifi_label(&w);
	n = wifi_build(&w, rows, 4, &heading);

	printf("a small buffer:\n");
	ck(n <= 4, "never returns more rows than it was offered");
}


/* ---------- the two MENU-button menus ------------------------------------- */

static const char *val(const menu_row *r) { return r->value ? r->value : ""; }

/* A device with no network. Three rows depend on one, and all three have to
 * say so rather than silently doing nothing: Over The Hare, Box Art, and Box
 * Art's counterpart in the system menu. */
static bool has_label(const menu_row *rows, int n, const char *label);
/* The first page's rows on a device with everything: Play Time, the transfer, Games,
 * Appearance, Wi-Fi & Bluetooth, System Settings, Updates and Help */
#define TOP_ROWS 8
static const menu_row *by_id(const sys_ui *u, const menu_row *rows, int n, pm_row id);

static void tortos_menu_offline(void)
{
	sys_ui u;
	menu_bufs b;
	menu_row rows[MENU_MAX_ROWS];
	const char *heading;
	int n;

	memset(&u, 0, sizeof u);
	u.ss_have = true;   /* the full menu; its hiding is checked on its own */
	u.name_speed = "Normal";
	u.list_view = "Normal";
	u.wifi = WIFI_OFF;
	u.cards = "Plain Jane";
	u.cards_dir = "Horizontal";
	u.menu_color = "ChaOS Orange";
	u.glass = "Off";
	u.glow = "100%";
	u.wallpaper = "Off";
	u.auto_off = 120;
	u.clock = "Oct 3, 6:12 AM";
	n = sys_menu_build(&u, rows, &b, &heading);

	printf("ChaOS menu, radio off:\n");
	ck(n == TOP_ROWS, "every row is filled");
	ck(!strcmp(heading, "ChaOS"), "heading");
	/* The look rows, on their own pages under Appearance */
	u.page = MP_LOOK;
	n = sys_menu_build(&u, rows, &b, &heading);
	ck(n == 5 && !strcmp(heading, "Appearance") && has_label(rows, n, "UI Theme & Direction") && has_label(rows, n, "Menu Color & Glass") &&
	   has_label(rows, n, "Shelf Background") && has_label(rows, n, "UI CRT Filter") && has_label(rows, n, "Shelves"),
	   "the Appearance page holds the look's pages, under its own heading");
	ck(!strcmp(val(by_id(&u, rows, n, PM_GLASS)), "Off") && (*by_id(&u, rows, n, PM_GLASS)).live, "Glass says its plastic");
	ck(!strcmp(val(by_id(&u, rows, n, PM_GLOW)), "100%") && by_id(&u, rows, n, PM_GLOW)->cycles, "Glow says how much");
	ck(!by_id(&u, rows, n, PM_CRT)->value && by_id(&u, rows, n, PM_CRT)->opens && !by_id(&u, rows, n, PM_CRT)->toggle, "UI CRT Filter only opens its page, where its switch is");
	ck(!strcmp(val(by_id(&u, rows, n, PM_WALLPAPER)), "Off") && by_id(&u, rows, n, PM_WALLPAPER)->opens, "Wallpaper says whether, and opens its page");
	{
		sys_ui q = u;
		menu_row r2[MENU_MAX_ROWS];
		menu_bufs b2;
		const char *h2;

		q.glow = NULL;
		ck(sys_menu_build(&q, r2, &b2, &h2) == n && !has_label(r2, n, "Shelf Background") && has_label(r2, n, "Shelf Wallpaper"),
		   "no Shelf Glow where the theme has none, and Shelf Wallpaper alone is no page: it is on Appearance");
	}
	ck(!strcmp(val(by_id(&u, rows, n, PM_COLOR)), "ChaOS Orange") && (*by_id(&u, rows, n, PM_COLOR)).live,
	   "Menu Color names the accent, and is reachable offline");
	/* ChaOS: Shelves, the same way */
	u.page = MP_SHELVES;
	n = sys_menu_build(&u, rows, &b, &heading);
	ck(n == 6 && !strcmp(heading, "Shelves") && has_label(rows, n, "Game List View") &&
	   has_label(rows, n, "Shelf Order") && has_label(rows, n, "Show or Hide Shelves"),
	   "the Shelves page holds the shelf rows, under its own heading");
	u.page = MP_SHOWN;
	n = sys_menu_build(&u, rows, &b, &heading);
	ck(n == 4 && !strcmp(heading, "Show or Hide Shelves") && has_label(rows, n, "Show Muse"), "and which shelves show are together");
	/* ChaOS: Games, the same way: its page, and one row for it */
	u.page = MP_GAMES;
	n = sys_menu_build(&u, rows, &b, &heading);
	ck(!strcmp(heading, "Games") && has_label(rows, n, "RomM") && has_label(rows, n, "Get Box Art") &&
	   has_label(rows, n, "RetroAchievements") && has_label(rows, n, "Get Homebrew") && has_label(rows, n, "Organize Games") &&
	   has_label(rows, n, "Syncthing") && !strcmp(val(by_id(&u, rows, n, PM_SYNC)), "Off"),
	   "the Games page holds where they come from, their art and achievements, under its own heading");
	u.page = MP_ORGANIZE;
	n = sys_menu_build(&u, rows, &b, &heading);
	ck(n == 3 && has_label(rows, n, "Sort Mono & Color Games") && has_label(rows, n, "Multi-Disc Games") &&
	   has_label(rows, n, "Convert Discs to CHD"), "and Organize Games what is done to those on the card");
	u.page = MP_MAIN;
	n = sys_menu_build(&u, rows, &b, &heading);
	ck(has_label(rows, n, "Games") && !has_label(rows, n, "RomM") && !has_label(rows, n, "Syncthing") && !has_label(rows, n, "Get Box Art"),
	   "the menu has Games in their place");
	ck(has_label(rows, n, "Appearance") && !has_label(rows, n, "UI Theme"),
	   "the menu holds Appearance in their place, not the look rows");
	ck(!strcmp(val(by_id(&u, rows, n, PM_WIFI)), "off"), "Wi-Fi reads off");
	ck(!strcmp(val(by_id(&u, rows, n, PM_XFER)), "needs Wi-Fi"), "OTH says why it is dead");
	ck(!(*by_id(&u, rows, n, PM_XFER)).live, "OTH is not selectable offline");
	ck(!strcmp(val(by_id(&u, rows, n, PM_SCRAPE)), "needs Wi-Fi"), "Box Art says why");
	ck(!(*by_id(&u, rows, n, PM_SCRAPE)).live, "Box Art is not selectable offline");
	ck(!strcmp(val(by_id(&u, rows, n, PM_ACHIEVEMENTS)), "sign in"), "Cheevos invites a sign in");
	ck((*by_id(&u, rows, n, PM_ACHIEVEMENTS)).live, "Cheevos is reachable signed out");
	ck(!strcmp(val(by_id(&u, rows, n, PM_SLEEP)), "2m"), "120s reads as 2m");
	ck(!strcmp((*by_id(&u, rows, n, PM_CLOCK)).label, "Date & Time") &&
	   !strcmp(val(by_id(&u, rows, n, PM_CLOCK)), "Oct 3, 6:12 AM"), "Date & Time reads the time");
	ck((*by_id(&u, rows, n, PM_CLOCK)).live, "and opens with no network: it is how the Pixel gets one");
	u.page = MP_THEME;
	n = sys_menu_build(&u, rows, &b, &heading);
	ck(!strcmp(val(by_id(&u, rows, n, PM_THEME)), "Plain Jane"), "the card set names itself");
	ck(!strcmp(val(by_id(&u, rows, n, PM_DIR)), "Horizontal"), "and so does the direction");
	ck((*by_id(&u, rows, n, PM_DIR)).live, "UI Direction is reachable offline too");
	ck((*by_id(&u, rows, n, PM_THEME)).live, "UI Theme is reachable offline, being a look and not a service");
	u.page = MP_MAIN;
	n = sys_menu_build(&u, rows, &b, &heading);
	/* Live since 2026-09-06, when the pairing screen landed. The row used to
	 * be dead and read "not yet", which was true of the screen and false of
	 * the feature - game audio had been going to a headset for three days. */
	ck((*by_id(&u, rows, n, PM_BT)).live, "Bluetooth is reachable now that pairing exists");
	/* Off said "not connected", which read as on and looking (2026-11-27) */
	u.bt_off = true;
	u.bt_name = "Shokz";
	n = sys_menu_build(&u, rows, &b, &heading);
	ck(!strcmp(val(by_id(&u, rows, n, PM_BT)), "off"), "Bluetooth off says off");
	u.bt_starting = true;
	n = sys_menu_build(&u, rows, &b, &heading);
	ck(!strcmp(val(by_id(&u, rows, n, PM_BT)), "starting"), "on its way up at boot, starting");
	u.bt_starting = false;
	u.bt_off = false;
	n = sys_menu_build(&u, rows, &b, &heading);
	ck(!strcmp(val(by_id(&u, rows, n, PM_BT)), "Shokz"), "on, the headset it plays to");
	u.bt_name = NULL;
	n = sys_menu_build(&u, rows, &b, &heading);
	ck(!strcmp(val(by_id(&u, rows, n, PM_BT)), "not connected"), "on with none, not connected");
	/* Always reachable, even with no radio and no cable: it is the row you go
	 * to in order to say "not Bluetooth", so it must not vanish with the thing
	 * it refuses. */
	ck((*by_id(&u, rows, n, PM_AUDIO)).live, "Audio Output is reachable offline");
	ck(!strcmp(val(by_id(&u, rows, n, PM_AUDIO)), "auto (speaker)"),
	   "and Auto names where it landed rather than only saying Auto");
	/* Directly under it, and as reachable: someone who hears with one ear
	 * needs it with no radio and no cable as much as with both. */
	ck(PM_CHANNELS == PM_AUDIO + 1, "Audio Channels sits under Audio Output");
	ck(!strcmp((*by_id(&u, rows, n, PM_CHANNELS)).label, "Audio Channels") && (*by_id(&u, rows, n, PM_CHANNELS)).live,
	   "Audio Channels is reachable offline");
	ck(!strcmp(val(by_id(&u, rows, n, PM_CHANNELS)), "stereo"), "and reads stereo until it is set");
}

/* The row names the choice, not what a speaker makes of it: mono left stays
 * mono left with the cable out, where the speaker plays it as mono. */
static void channels_row(void)
{
	sys_ui u;
	menu_bufs b;
	menu_row rows[MENU_MAX_ROWS];
	const char *heading;
	int n;
	static const char *const want[AOUT_CHANNELS_COUNT] = {
		"stereo", "mono", "mono left", "mono right",
	};
	int c;

	memset(&u, 0, sizeof u);
	printf("the Audio Channels row:\n");
	u.audio_dest = AOUT_SPK;
	for (c = 0; c < AOUT_CHANNELS_COUNT; c++) {
		u.audio_channels = (aout_channels)c;
		n = sys_menu_build(&u, rows, &b, &heading);
		ck(!strcmp(val(by_id(&u, rows, n, PM_CHANNELS)), want[c]), "each choice names itself");
	}
}

/* The row has to say a PLACE. "Auto" alone makes the player guess which of
 * three they are about to hear. */
static void audio_row(void)
{
	sys_ui u;
	menu_bufs b;
	menu_row rows[MENU_MAX_ROWS];
	const char *heading;
	int n;

	memset(&u, 0, sizeof u);
	printf("the Audio Output row:\n");

	u.audio_policy = AOUT_AUTO;
	u.audio_dest = AOUT_WIRED;
	n = sys_menu_build(&u, rows, &b, &heading);
	ck(!strcmp(val(by_id(&u, rows, n, PM_AUDIO)), "auto (wired)"), "auto, on a cable");

	u.audio_dest = AOUT_BT;
	n = sys_menu_build(&u, rows, &b, &heading);
	ck(!strcmp(val(by_id(&u, rows, n, PM_AUDIO)), "auto (bluetooth)"), "auto, on a headset");

	/* Pinned says the place with no "auto", because there is no rule left to
	 * describe - it is just where the sound is. */
	u.audio_policy = AOUT_SPEAKER;
	u.audio_dest = AOUT_SPK;
	n = sys_menu_build(&u, rows, &b, &heading);
	ck(!strcmp(val(by_id(&u, rows, n, PM_AUDIO)), "speaker"), "pinned reads as the place");

	/* Pinned to Speaker with a cable in is still the cable: the pin refuses
	 * Bluetooth, never the jack. */
	u.audio_dest = AOUT_WIRED;
	n = sys_menu_build(&u, rows, &b, &heading);
	ck(!strcmp(val(by_id(&u, rows, n, PM_AUDIO)), "wired"),
	   "and a cable still shows through the Speaker pin");
}

/* Connected and signed in. The Wi-Fi row shows the network's NAME - a settings
 * row says what the setting is, and the address lives on the About page. */
static void tortos_menu_online(void)
{
	sys_ui u;
	menu_bufs b;
	menu_row rows[MENU_MAX_ROWS];
	const char *heading;
	int n;

	memset(&u, 0, sizeof u);
	u.ss_have = true;   /* the full menu; its hiding is checked on its own */
	u.name_speed = "Normal";
	u.list_view = "Normal";
	u.wifi = WIFI_CONNECTED;
	u.ssid = "kitchen";
	u.ra_in = true;
	u.ra_name = "eric";
	u.auto_off = 0;
	n = sys_menu_build(&u, rows, &b, &heading);

	ck(n == TOP_ROWS, "row count does not depend on the network");
	printf("ChaOS menu, connected:\n");
	ck(!strcmp(val(by_id(&u, rows, n, PM_WIFI)), "kitchen"), "Wi-Fi shows the network name");
	ck((*by_id(&u, rows, n, PM_XFER)).live && !(*by_id(&u, rows, n, PM_XFER)).value, "OTH is live and unqualified");
	ck((*by_id(&u, rows, n, PM_SCRAPE)).live, "Box Art is live");
	ck(!strcmp(val(by_id(&u, rows, n, PM_ACHIEVEMENTS)), "eric"), "Cheevos shows the account");
	ck(!strcmp(val(by_id(&u, rows, n, PM_SLEEP)), "never"), "0s reads as never");

	/* THE SCREENSCRAPER ROW HAS THREE STATES, one more than the Cheevos row
	 * beside it: the developer key comes from the environment at build time,
	 * so a build can exist that cannot sign anyone in at all. That state is
	 * the one worth pinning - a row that opens a keyboard and then refuses
	 * whatever is typed would look like a rejected password. */
	/* Recently Played is a switch like the Wi-Fi and audio ones: always there,
	 * since it is the shelf that is hidden, not the setting. */
	printf("Shelf switches:\n");
	u.page = MP_SHOWN;
	u.recent = "On";
	u.fav_shelf = "On";
	u.muse_shelf = "Off";
	u.lore_shelf = "On";
	n = sys_menu_build(&u, rows, &b, &heading);
	ck(has_label(rows, n, "Show Recently Played") && (*by_id(&u, rows, n, PM_RECENT)).toggle &&
	   !strcmp(val(by_id(&u, rows, n, PM_RECENT)), "On"), "Show Recently Played, a switch that says On");
	ck(has_label(rows, n, "Show Favorites") && (*by_id(&u, rows, n, PM_SHELF_FAV)).toggle,
	   "Show Favorites, a switch");
	ck(has_label(rows, n, "Show Muse") && (*by_id(&u, rows, n, PM_SHELF_MUSE)).toggle &&
	   !strcmp(val(by_id(&u, rows, n, PM_SHELF_MUSE)), "Off") &&
	   by_id(&u, rows, n, PM_SHELF_MUSE)->hint &&
	   strstr(by_id(&u, rows, n, PM_SHELF_MUSE)->hint, "SELECT"),
	   "Show Muse, whose description says SELECT still opens Muse");
	/* ChaOS: Lore's card its own switch (the maintainer, 2026-12-03) */
	ck(has_label(rows, n, "Show Lore") && (*by_id(&u, rows, n, PM_SHELF_LORE)).toggle &&
	   !strcmp(val(by_id(&u, rows, n, PM_SHELF_LORE)), "On") &&
	   by_id(&u, rows, n, PM_SHELF_LORE)->hint &&
	   strstr(by_id(&u, rows, n, PM_SHELF_LORE)->hint, "START"),
	   "Show Lore, its own switch, whose description says START still opens Lore");
	u.page = MP_SHELVES;
	n = sys_menu_build(&u, rows, &b, &heading);
	ck(has_label(rows, n, "Shelf Order") && by_id(&u, rows, n, PM_SHELF_ORDER)->cycles &&
	   !strcmp(val(by_id(&u, rows, n, PM_SHELF_ORDER)), "Release Date"),
	   "Shelf Order, Release Date unless chosen, and it goes round");
	ck(has_label(rows, n, "Arrange Shelves") && by_id(&u, rows, n, PM_SHELF_ARRANGE)->opens &&
	   by_id(&u, rows, n, PM_SHELF_ARRANGE)->hint,
	   "Arrange Shelves, beside it, opens its own screen");
	ck(has_label(rows, n, "Show Shelf Name") && by_id(&u, rows, n, PM_SHELF_NAME)->toggle &&
	   !strcmp(val(by_id(&u, rows, n, PM_SHELF_NAME)), "On") && by_id(&u, rows, n, PM_SHELF_NAME)->hint,
	   "Show Shelf Name, a switch, on unless turned off, with its note");
	ck(has_label(rows, n, "Show Game Count") && by_id(&u, rows, n, PM_SHELF_COUNT)->toggle &&
	   !strcmp(val(by_id(&u, rows, n, PM_SHELF_COUNT)), "On"), "Show Game Count, a switch, on unless turned off");
	u.recent = "Off";
	n = sys_menu_build(&u, rows, &b, &heading);
	ck(!strcmp(val(by_id(&u, rows, n, PM_RECENT)), "Off"), "and Off when it is turned off");
	u.page = MP_MAIN;
	n = sys_menu_build(&u, rows, &b, &heading);
	ck(!has_label(rows, n, "Show Recently Played") && !has_label(rows, n, "Show Muse"),
	   "on the Shelves page, not the menu");
	ck(!has_label(rows, n, "Shelves"), "nor a Shelves row on the menu itself");
	u.page = MP_LOOK;
	n = sys_menu_build(&u, rows, &b, &heading);
	ck(has_label(rows, n, "Shelves") && by_id(&u, rows, n, PM_SHELVES)->opens,
	   "Appearance has the Shelves row that opens it");
	u.page = MP_MAIN;
	u.recent = u.fav_shelf = u.muse_shelf = NULL;
	/* Whisper Mode's quiet steps are everyone's from 2.9.7-test: no row */
	u.page = MP_SOUND;
	n = sys_menu_build(&u, rows, &b, &heading);
	ck(n == 2 && !has_label(rows, n, "Whisper Mode"), "no Whisper Mode row");
	printf("Game List View:\n");
	u.page = MP_SHELVES;
	u.list_view = NULL;
	n = sys_menu_build(&u, rows, &b, &heading);
	ck(n == 4 && !has_label(rows, n, "Game List View") &&
	   !has_label(rows, n, "Show Shelf Name"), "not there in Cubic, nor Show Shelf Name");
	u.list_view = "List";
	n = sys_menu_build(&u, rows, &b, &heading);
	ck(has_label(rows, n, "Game List View") && !strcmp(val(by_id(&u, rows, n, PM_LISTVIEW)), "List"),
	   "there otherwise, saying which");
	ck(has_label(rows, n, "Show Shelf Name") && !by_id(&u, rows, n, PM_SHELF_NAME)->live, "Show Shelf Name stays with the List, dim: the List names its shelf");
	u.list_view = "Normal";
	n = sys_menu_build(&u, rows, &b, &heading);
	{
		int lv = -1, sn = -1, k;
		for (k = 0; k < n; k++) {
			if (rows[k].label && !strcmp(rows[k].label, "Game List View")) lv = k;
			if (rows[k].label && !strcmp(rows[k].label, "Show Shelf Name")) sn = k;
		}
		ck(lv >= 0 && sn == lv + 1, "and right under Game List View");
	}

	printf("Transition Speed:\n");
	u.page = MP_THEME;
	u.glow = "100%";
	u.name_speed = NULL;
	n = sys_menu_build(&u, rows, &b, &heading);
	ck(n == 3 && !by_id(&u, rows, n, PM_SPEED)->live && !by_id(&u, rows, n, PM_SPEED)->cycles,
	   "dim with a theme that does not move, and in its place");
	u.name_speed = "Fast";
	n = sys_menu_build(&u, rows, &b, &heading);
	ck(n == 3 && has_label(rows, n, "Transition Speed") &&
	   !strcmp(val(by_id(&u, rows, n, PM_SPEED)), "Fast"), "there with ChaOS Pixel Names, saying its speed");

	printf("the ScreenScraper account row:\n");
	u.page = MP_GAMES;
	u.ss_have = false;
	n = sys_menu_build(&u, rows, &b, &heading);
	const int k = n;
	ck(!has_label(rows, n, "ScreenScraper"),
	   "a build with no key has no ScreenScraper row at all");

	u.ss_have = true;
	n = sys_menu_build(&u, rows, &b, &heading);
	ck(!strcmp(val(by_id(&u, rows, n, PM_SS)), "sign in"), "a key with no account invites one");
	ck((*by_id(&u, rows, n, PM_SS)).live, "and opens");

	u.ss_in = true;
	u.ss_name = "someone";
	n = sys_menu_build(&u, rows, &b, &heading);
	ck(!strcmp(val(by_id(&u, rows, n, PM_SS)), "someone"), "an account shows its name");
	ck((*by_id(&u, rows, n, PM_SS)).live, "and stays open, to change it");
	ck(n == k + 1, "and none of that changes the row count");
	u.page = MP_MAIN;

	/* Controls needs nothing of the device - no network, no account, no
	 * card - so it is live in every state this menu can be in, and it sits
	 * with About at the end where the rows you only read live. */
	printf("Sticks:\n");
	{
		sys_ui p = u;

		p.page = MP_SYSTEM;
		n = sys_menu_build(&p, rows, &b, &heading);
		ck(n == 5 && !has_label(rows, n, "Stick Settings") && !has_label(rows, n, "Sticks & Home Button"), "not on a Brick");
		p.sticks = true;
		n = sys_menu_build(&p, rows, &b, &heading);
		ck(n == 6 && has_label(rows, n, "Stick Settings") && (*by_id(&p, rows, n, PM_STICKS)).opens,
		   "with sticks and no Home button, no page for the one row: it is on System Settings");
		ck(!has_label(rows, n, "Home Button"), "no Home Button where there is none");
		p.home_key = "Go Home";
		n = sys_menu_build(&p, rows, &b, &heading);
		ck(n == 6 && has_label(rows, n, "Sticks & Home Button") && !has_label(rows, n, "Stick Settings"), "on a Brick Pro, a page for the two");
		p.page = MP_STICKS;
		n = sys_menu_build(&p, rows, &b, &heading);
		ck(n == 2 && has_label(rows, n, "Stick Settings") && !strcmp(val(by_id(&p, rows, n, PM_HOMEKEY)), "Go Home") &&
		   (*by_id(&p, rows, n, PM_HOMEKEY)).cycles, "with what each does");
		/* ChaOS: Top USB-C Port, only where the kernel has that port */
		p.page = MP_SOUND;
		n = sys_menu_build(&p, rows, &b, &heading);
		ck(n == 2 && !has_label(rows, n, "Top USB-C Port"), "no Top USB-C Port without one");
		p.top_usb = "Off";
		n = sys_menu_build(&p, rows, &b, &heading);
		ck(n == 3 && !strcmp(val(by_id(&p, rows, n, PM_TOPUSB)), "Off") &&
		   (*by_id(&p, rows, n, PM_TOPUSB)).toggle, "there with one, a switch");
		p.page = MP_LOOK;
		n = sys_menu_build(&p, rows, &b, &heading);
		ck(!has_label(rows, n, "LED Lights"), "no LED Lights where there are none");
		p.lights = "On";
		ck(sys_menu_build(&p, rows, &b, &heading) == n + 1 && !strcmp(val(by_id(&p, rows, n + 1, PM_LIGHTS)), "On") &&
		   by_id(&p, rows, n + 1, PM_LIGHTS)->opens, "on Appearance where there are (the maintainer, 2027-01-01), opening its page");
		p.page = MP_TEST;
		n = sys_menu_build(&p, rows, &b, &heading);
		/* ChaOS: Hardware Test, by id: each opens its own screen */
		ck(!strcmp((*by_id(&p, rows, n, PM_BTNTEST)).label, "Button Test") && (*by_id(&p, rows, n, PM_BTNTEST)).opens &&
		   !strcmp((*by_id(&p, rows, n, PM_SCRTEST)).label, "Screen Test") && (*by_id(&p, rows, n, PM_SCRTEST)).opens,
		   "Button Test and Screen Test, each by its id, on System Settings");
		n = sys_menu_build(&u, rows, &b, &heading);
	}
	printf("the Controls row:\n");
	ck(!strcmp((*by_id(&u, rows, n, PM_CONTROLS)).label, "Controls"), "it is there");
	ck((*by_id(&u, rows, n, PM_CONTROLS)).live, "and live with the radio down and nobody signed in");
	ck(!(*by_id(&u, rows, n, PM_CONTROLS)).value, "and says nothing in the value column");
	ck(PM_CONTROLS == PM_ABOUT - 1, "and sits just above About TortOS");
}

/* Connecting and idle are not the same as off, and the row must not flatten
 * them: "not connected" and "connecting" answer different questions. */
static void wifi_row_wording(void)
{
	sys_ui u;
	menu_bufs b;
	menu_row rows[MENU_MAX_ROWS];
	const char *heading;
	int n;

	memset(&u, 0, sizeof u);
	printf("the Wi-Fi row's three off states:\n");

	u.wifi = WIFI_CONNECTING;
	n = sys_menu_build(&u, rows, &b, &heading);
	ck(!strcmp(val(by_id(&u, rows, n, PM_WIFI)), "connecting"), "connecting");

	u.wifi = WIFI_IDLE;
	n = sys_menu_build(&u, rows, &b, &heading);
	ck(!strcmp(val(by_id(&u, rows, n, PM_WIFI)), "not connected"), "up but unassociated");

	/* Connected with no name yet: better to say nothing useful than to print
	 * an empty value where a network name belongs. */
	u.wifi = WIFI_CONNECTED;
	u.ssid = "";
	n = sys_menu_build(&u, rows, &b, &heading);
	ck(val(by_id(&u, rows, n, PM_WIFI))[0] != 0, "connected with no SSID still says something");
}

/* The system menu. Games and Core carry real values, so a wrong count here is
 * a row lying about the machine it describes. */
static void system_menu(void)
{
	sys_ui u;
	menu_bufs b;
	menu_row rows[MENU_MAX_ROWS];
	const char *heading;
	int n;

	memset(&u, 0, sizeof u);
	u.ss_have = true;   /* the full menu; its hiding is checked on its own */
	u.name_speed = "Normal";
	u.list_view = "Normal";
	u.games = true;
	u.wifi = WIFI_CONNECTED;
	u.sys_name = "Game Boy";
	u.sys_core = "gambatte";
	u.game_count = 412;
	u.shader = "On";
	u.overlay = "Clean Frame";
	u.overscan = "Top & Bottom";
	u.shape = "TV";      /* ChaOS: Aspect Shape, so every row is where its id is */
	n = sys_menu_build(&u, rows, &b, &heading);

	printf("system menu:\n");
	ck(n == SM_ROWS - 2 - 5, "every row is filled (Controls Layout is Ports', Left Stick as D-Pad PICO-8's), Display in place of five");
	ck(!strcmp(heading, "Game Boy"), "heading is the system, not TortOS");
	ck(!strcmp(val(&rows[SM_GAMES]), "412"), "the count is the real one");
	ck(!strcmp(val(&rows[SM_CORE]), "gambatte"), "the core is the real one");
	ck(sm_at(rows, n, SM_LOOK)->opens && sm_at(rows, n, SM_RESCAN)->live, "the rows that do something are live");
	ck(!rows[SM_GAMES].live && !rows[SM_CORE].live, "reported facts are not rows to press");
	ck(sm_at(rows, n, SM_BOXART)->live, "Box Art is live on a network");
	u.look_page = true;
	n = sys_menu_build(&u, rows, &b, &heading);
	ck(n == 5 && !strcmp(heading, "Display"), "how it looks is on its own page, Display");
	ck(!strcmp(val(sm_at(rows, n, SM_SHADER)), "On"), "the shader's state is passed through");
	ck(!strcmp(val(sm_at(rows, n, SM_OVERLAY)), "Clean Frame"), "and the overlay's name");
	ck(!strcmp(sm_at(rows, n, SM_OVERSCAN)->label, "Crop Overscan") && !strcmp(val(sm_at(rows, n, SM_OVERSCAN)), "Top & Bottom")
	   && sm_at(rows, n, SM_OVERSCAN)->cycles, "Crop Overscan carries its choice, and goes round them");
	u.look_page = false;

	/* The same menu with the radio down. Only Box Art changes. */
	u.wifi = WIFI_OFF;
	n = sys_menu_build(&u, rows, &b, &heading);
	ck(!sm_at(rows, n, SM_BOXART)->live, "Box Art dies with the radio");
	ck(!strcmp(val(sm_at(rows, n, SM_BOXART)), "needs Wi-Fi"), "and says why");
	ck(sm_at(rows, n, SM_RESCAN)->live, "Rescan does not need a network");

	/* Favorites, which is not a system: no core and no folder, so four of the
	 * six rows have nothing to describe and one of them - Display Mode -
	 * would give a game a different aspect depending on the shelf it was
	 * launched from. */
	{
		sys_ui f = u;
		menu_row frows[MENU_MAX_ROWS];
		menu_bufs fb;
		const char *fhead = NULL;
		int fn, k;

		f.fav = true;   /* by what it has: no core, no folder */
		f.sys_name = "Favorites";
		f.sys_core = "";
		fn = sys_menu_build(&f, frows, &fb, &fhead);
		printf("the Favorites shelf's menu:\n");
		ck(fn == SM_FAV_ROWS, "two rows and a count, not six");
		ck(!strcmp(frows[0].label, "Games"), "how many are on it");
		ck(!strcmp(frows[1].label, "Sort By"), "and what order they are in");
		for (k = 0; k < fn; k++) {
			ck(strcmp(frows[k].label, "Core") != 0, "no Core: it has none");
			ck(strcmp(frows[k].label, "Display Mode") != 0,
			   "no Display Mode: the owner's system decides that");
			ck(strcmp(frows[k].label, "Get Box Art") != 0, "no Box Art: no folder");
			ck(strcmp(frows[k].label, "Rescan Folder") != 0, "and nothing to rescan");
		}
	}

	/* Muse, which is not a system either: no core, no ROM folder, no display
	 * mode. What it does have is a folder of music, two orders to see it in,
	 * and Rescan Folder for music copied in. */
	{
		sys_ui m = u;
		menu_row mrows[MENU_MAX_ROWS];
		menu_bufs mb;
		const char *mhead = NULL;
		int mn, k;

		m.muse = true;
		m.sys_name = "Muse";
		m.sys_core = "";
		m.game_count = 7;
		m.sort = NULL;
		m.wifi = WIFI_CONNECTED;     /* the case above left the radio down */
		mn = sys_menu_build(&m, mrows, &mb, &mhead);
		printf("Muse's shelf menu:\n");
		/* ChaOS: no Style row (2026-12-19): Classic is the one look */
		ck(mn == 7, "seven rows with only music");
		ck(!strcmp(mrows[0].label, "Albums") && !strcmp(val(&mrows[0]), "7"),
		   "how many albums");
		ck(!strcmp(mrows[1].label, "Sort By") && mrows[1].live &&
		   !strcmp(val(&mrows[1]), "Artist"),
		   "Sort By, and by artist when nothing says otherwise");
		ck(!strcmp(mrows[2].label, "Lock Screen") && !mrows[2].live &&
		   !strcmp(val(&mrows[2]), "while playing"),
		   "Lock Screen, dead and saying why with nothing playing");
		ck(!strcmp(mrows[3].label, "Glass") && !mrows[3].live && !strcmp(val(&mrows[3]), "Off in Appearance"),
		   "Glass, dead and saying why with none in Appearance");
		ck(!strcmp(mrows[4].label, "Colors") && mrows[4].live && mrows[4].cycles &&
		   !strcmp(val(&mrows[4]), "Light"), "Colors, Light to begin with");
		ck(!strcmp(mrows[5].label, "Album Art") && mrows[5].live,
		   "covers to fetch, on a network");
		ck(!strcmp(mrows[6].label, "Rescan Folder") && mrows[6].live,
		   "and a rescan that works");
		m.muse_playing = true;
		sys_menu_build(&m, mrows, &mb, &mhead);
		ck(mrows[2].live && !val(&mrows[2])[0], "Lock Screen live while music plays");
		m.muse_playing = false;
		m.sort = "Album";
		m.wifi = WIFI_OFF;
		sys_menu_build(&m, mrows, &mb, &mhead);
		ck(!strcmp(val(&mrows[1]), "Album"), "the order it is in");
		ck(!mrows[5].live && !strcmp(val(&mrows[5]), "needs Wi-Fi"),
		   "Album Art says why it cannot, off the network");
		ck(mrows[1].live && mrows[6].live,
		   "and neither Sort By nor Rescan Folder needs one");
		for (k = 0; k < mn; k++) {
			ck(strcmp(mrows[k].label, "Core") != 0, "no Core: it has none");
			ck(strcmp(mrows[k].label, "Display Mode") != 0, "no Display Mode");
		}

		/* Lore's card, the books (2026-11-12): the same rows but Album Art,
		 * the count in books and the orders a book goes by. No Show row on
		 * either card, now that each is one kind. */
		m.sort = NULL;
		m.wifi = WIFI_CONNECTED;
		m.sys_name = "Lore";
		m.muse_books = true;
		m.game_count = 2;
		mn = sys_menu_build(&m, mrows, &mb, &mhead);
		/* and Reading Size, the read-along page's words, Lore's alone; no
		 * Style (2026-12-19) */
		ck(mn == 7, "seven rows on Lore's card");
		ck(!strcmp(mrows[0].label, "Books") && !strcmp(val(&mrows[0]), "2"),
		   "how many books");
		ck(!strcmp(mrows[1].label, "Sort By") && !strcmp(val(&mrows[1]), "Author"),
		   "by author when nothing says otherwise");
		ck(!strcmp(mrows[2].label, "Lock Screen") &&
		   !strcmp(mrows[3].label, "Reading Size") && !strcmp(val(&mrows[3]), "Medium") &&
		   !strcmp(mrows[4].label, "Glass") && !strcmp(mrows[5].label, "Colors") && !strcmp(val(&mrows[5]), "Light") && mrows[5].cycles &&
		   !strcmp(mrows[6].label, "Rescan Folder"),
		   "then Lock Screen, Reading Size (Medium), Colors (Light) and Rescan Folder");
		for (k = 0; k < mn; k++) {
			ck(strcmp(mrows[k].label, "Album Art") != 0,
			   "no Album Art on books: MusicBrainz knows records");
			ck(strcmp(mrows[k].label, "Show") != 0, "no Show row");
		}
		{
			sm_muse_row ids[SM_MUSE_ROWS];

			ck(sys_menu_muse_rows(true, false, ids) == 7 && ids[1] == SMM_SORT &&
			   ids[2] == SMM_LOCK && ids[3] == SMM_TEXT && ids[4] == SMM_GLASS && ids[5] == SMM_COLORS && ids[6] == SMM_RESCAN,
			   "books: the count, Sort By, Lock Screen, Reading Size, Glass, Colors and Rescan Folder");
			ck(sys_menu_muse_rows(false, false, ids) == SM_MUSE_ROWS, "music: every row, Album Art included");
		}
		/* Glass in Appearance, and theirs on and off: one of the two rows
		 * is ever the one in use, and both say what is so */
		{
			int k2, on, row;

			for (k2 = 0; k2 <= 1; k2++) for (on = 0; on <= 1; on++) {
				m.muse_books = k2;
				m.glass = "Atomic Purple";
				m.cl_glass = on;
				m.colors = "Sepia";
				(void)sys_menu_build(&m, mrows, &mb, &mhead);
				row = k2 ? 4 : 3;
				ck(mrows[row].live && !strcmp(val(&mrows[row]), on ? "On" : "Off"), "their Glass, on or off");
				ck(mrows[row + 1].live == !on && mrows[row + 1].cycles == !on &&
				   !strcmp(val(&mrows[row + 1]), on ? "Glass" : "Sepia"), "their Colors, live without it");
			}
			m.muse_books = true;
			m.glass = m.colors = NULL;
			m.cl_glass = false;
		}
		/* ChaOS: no Slider row (2026-12-25: its switch is the drawer's),
		 * and in each of the four menus it can be, each row what its id says */
		{
			int books, nw;

			for (books = 0; books <= 1; books++)
				for (nw = 0; nw <= 1; nw++) {
					sm_muse_row ids[SM_MUSE_ROWS];
					int nn, j;

					m.muse_books = books;
					m.no_wifi = nw;
					mn = sys_menu_build(&m, mrows, &mb, &mhead);
					nn = sys_menu_muse_rows(books, nw, ids);
					ck(mn == nn, "the build and the ids agree on how many rows");
					for (j = 0; j < nn && j < mn; j++) {
						ck(mrows[j].id == MENU_ID(ids[j]), "each row is what its id says");
						ck(strcmp(mrows[j].label, "Slider") != 0, "no Slider row");
					}
					ck(!strcmp(mrows[mn - 1].label, "Rescan Folder") && ids[nn - 1] == SMM_RESCAN,
					   "and Rescan Folder last, by its id");
				}
		}
	}
}

/* The labels, on their own. A row that reads "90s" for a minute and a half
 * would be wrong in a way no screenshot makes obvious. */
static void auto_off_words(void)
{
	char s[16];
	struct { int sec; const char *want; } t[] = {
		{ 0, "never" }, { 30, "30s" }, { 60, "1m" },
		{ 120, "2m" }, { 300, "5m" }, { 600, "10m" },
	};
	size_t i;

	printf("auto off labels:\n");
	for (i = 0; i < sizeof t / sizeof t[0]; i++) {
		sys_menu_auto_off_label(t[i].sec, s, sizeof s);
		ck(!strcmp(s, t[i].want), t[i].want);
	}
}


/* ---------- where the cursor can go --------------------------------------- */

/* Walk the whole menu and collect every row the cursor can actually rest on.
 * A row that is drawn but cannot be selected is fine; a row that CAN be
 * selected and then does nothing when pressed is the defect. */
static int reachable(const menu_row *rows, int n, int *out, int max)
{
	int sel = 0, k = 0, i;

	if (!rows[0].live) sel = menu_step_sel(rows, n, 0, +1);
	if (!rows[sel].live) return 0;      /* nothing live at all */
	for (i = 0; i < n && k < max; i++) {
		out[k++] = sel;
		sel = menu_step_sel(rows, n, sel, +1);
		if (sel == out[0]) break;       /* wrapped */
	}
	return k;
}

static bool holds(const int *v, int n, int want)
{
	int i;
	for (i = 0; i < n; i++) if (v[i] == want) return true;
	return false;
}

/* Is the row with this id among the reachable ones? `got` holds positions in
 * the build, so each is turned into its id with the list the build came from. */
static bool holds_id(const sys_ui *u, const int *got, int k, pm_row id)
{
	pm_row ids[PM_ROWS];
	int i, cnt = sys_menu_tortos_rows(u, ids);

	for (i = 0; i < k; i++)
		if (got[i] >= 0 && got[i] < cnt && ids[got[i]] == id) return true;
	return false;
}

/* Is a row with this label among the ones the cursor reaches? By label,
 * because a console without a shader has one row fewer and the rest move. */
static bool reaches(const menu_row *rows, const int *got, int k, const char *label)
{
	int i;
	for (i = 0; i < k; i++) if (!strcmp(rows[got[i]].label, label)) return true;
	return false;
}

/* The migration of the system menu onto the runner changed this on purpose:
 * the cursor used to walk every row, including the four that only report a
 * fact. Now it visits what can be pressed. */
static void cursor_reaches(void)
{
	sys_ui u;
	menu_bufs b;
	menu_row rows[MENU_MAX_ROWS];
	const char *heading;
	int got[MENU_MAX_ROWS], n, k;

	memset(&u, 0, sizeof u);
	u.ss_have = true;   /* the full menu; its hiding is checked on its own */
	u.name_speed = "Normal";
	u.list_view = "Normal";
	u.games = true;
	u.wifi = WIFI_CONNECTED;
	u.sys_name = "NES"; u.sys_core = "nestopia";
	u.game_count = 3;
	n = sys_menu_build(&u, rows, &b, &heading);
	k = reachable(rows, n, got, MENU_MAX_ROWS);

	printf("system menu, what the cursor can reach:\n");
	ck(n == 9 && k == 7, "seven rows, not nine (Performance with them)");
	ck(reaches(rows, got, k, "Display") && !reaches(rows, got, k, "Overlay"), "Display, a page of two or more");
	u.look_page = true;
	n = sys_menu_build(&u, rows, &b, &heading);
	k = reachable(rows, n, got, MENU_MAX_ROWS);
	ck(reaches(rows, got, k, "Display Mode") && !strcmp(val(sm_at(rows, n, SM_DISPLAY)), "Integer"),
	   "Display Mode, Integer when nothing says otherwise");
	ck(!reaches(rows, got, k, "Shader"), "no Shader: nothing is made for the NES yet");
	ck(n == 2 && !strcmp(rows[1].label, "Overlay"), "and Overlay moves up into its place");
	ck(!reaches(rows, got, k, "Crop Overscan"), "no Crop Overscan where nothing can crop");
	u.look_page = false;
	n = sys_menu_build(&u, rows, &b, &heading);
	k = reachable(rows, n, got, MENU_MAX_ROWS);
	/* Live since sorting stopped being alphabetical-only. It was a
	 * placeholder for long enough that this check counted three. */
	ck(reaches(rows, got, k, "Sort By"), "Sort By");
	ck(reaches(rows, got, k, "Get Box Art"), "Get Box Art");
	ck(reaches(rows, got, k, "Rescan Folder"), "Rescan Folder");
	ck(reaches(rows, got, k, "Controls") && reaches(rows, got, k, "Rewind"),
	   "Controls (Button Mapping under it) and Rewind");
	ck(!holds(got, k, SM_GAMES) && !holds(got, k, SM_CORE),
	   "the reported facts are not stops");
	/* ChaOS: Performance (src/cpumode.h), by its id: the row that reads it
	 * is the row that sets it, whatever is shown around it */
	{
		int i, at = -1;

		for (i = 0; i < n; i++) if (rows[i].id == MENU_ID(SM_PERF)) at = i;
		ck(at >= 0 && !strcmp(rows[at].label, "Performance") && !strcmp(val(&rows[at]), "Auto") &&
		   rows[at].cycles, "Performance, Auto unless set, left and right going round");
		u.perf = "Max";
		n = sys_menu_build(&u, rows, &b, &heading);
		for (i = 0, at = -1; i < n; i++) if (rows[i].id == MENU_ID(SM_PERF)) at = i;
		ck(at >= 0 && !strcmp(val(&rows[at]), "Max"), "Performance says what is set");
		for (i = 0, at = -1; i < n; i++) if (rows[i].id == MENU_ID(SM_LAYOUT)) at = i;
		ck(at < 0, "no Controls Layout on a console's menu");
		u.perf = NULL;
		n = sys_menu_build(&u, rows, &b, &heading);
		k = reachable(rows, n, got, MENU_MAX_ROWS);
	}

	/* ChaOS: Dreamcast, whose emulator draws the picture its own way: the
	 * shelf's rows, box art, Controls and the CPU's speed */
	{
		sys_ui d = u;

		d.sys_name = "Dreamcast"; d.sys_core = "deadcast"; d.own_menu = true;
		d.shader = NULL; d.overscan = NULL;
		n = sys_menu_build(&d, rows, &b, &heading);
		k = reachable(rows, n, got, MENU_MAX_ROWS);
		ck(reaches(rows, got, k, "Sort By") && reaches(rows, got, k, "Performance") &&
		   reaches(rows, got, k, "Rescan Folder") && !reaches(rows, got, k, "Display") &&
		   !reaches(rows, got, k, "Overlay") && reaches(rows, got, k, "Controls") &&
		   !reaches(rows, got, k, "Rewind") && !reaches(rows, got, k, "Shader"),
		   "Dreamcast: Controls and Performance, and no row about the picture or rewind");
	}
	/* ChaOS: PICO-8, which runs outside the emulator */
	u.sys_name = "PICO-8"; u.sys_core = "pico8"; u.native = true;
	n = sys_menu_build(&u, rows, &b, &heading);
	k = reachable(rows, n, got, MENU_MAX_ROWS);
	ck(n == 5 && k == 3 && reaches(rows, got, k, "Sort By") && reaches(rows, got, k, "Rescan Folder") &&
	   reaches(rows, got, k, "Overlay") && !reaches(rows, got, k, "Display Mode") &&
	   !reaches(rows, got, k, "Performance"),
	   "PICO-8: Games, Core, Sort By, Overlay and Rescan Folder, and nothing else about the picture");
	/* ChaOS: on the Brick Pro, PICO-8's Left Stick as D-Pad, a switch, off
	 * to begin with, last; on a Brick, none (2026-12-12) */
	ck(!reaches(rows, got, k, "Left Stick as D-Pad"), "PICO-8 on a Brick: no Left Stick as D-Pad");
	{
	int i, at;

	u.sticks = true;
	n = sys_menu_build(&u, rows, &b, &heading);
	k = reachable(rows, n, got, MENU_MAX_ROWS);
	for (i = 0, at = -1; i < n; i++) if (rows[i].id == MENU_ID(SM_STICK)) at = i;
	ck(n == 6 && k == 4 && at >= 0 && reaches(rows, got, k, "Left Stick as D-Pad") && rows[at].toggle &&
	   !strcmp(val(&rows[at]), "Off") && at == n - 1 && rows[at - 1].id == MENU_ID(SM_RESCAN),
	   "PICO-8 on a Brick Pro: Left Stick as D-Pad, a switch, Off to begin with, after Rescan Folder");
	u.stick = "On";
	n = sys_menu_build(&u, rows, &b, &heading);
	for (i = 0, at = -1; i < n; i++) if (rows[i].id == MENU_ID(SM_STICK)) at = i;
	ck(at >= 0 && !strcmp(val(&rows[at]), "On"), "PICO-8's Left Stick as D-Pad says when it is on");
	u.stick = NULL;
	u.native = false; u.sys_name = "NES"; u.sys_core = "nestopia";
	n = sys_menu_build(&u, rows, &b, &heading);
	for (i = 0, at = -1; i < n; i++) if (rows[i].id == MENU_ID(SM_STICK)) at = i;
	ck(at < 0, "a console's shelf menu has no Left Stick as D-Pad (its game's menu has)");
	u.sticks = false;
	}

	/* ChaOS: Ports. Its Controls said MENU+SELECT saved and F2 fast
	 * forwarded, the console page, which no port does (2.7.9-test5): the
	 * ports' own page now, and none of the emulator's rows */
	u.ports = true; u.sys_name = "Ports"; u.sys_core = "port"; u.shader = "Off"; u.overscan = "Off";
	n = sys_menu_build(&u, rows, &b, &heading);
	k = reachable(rows, n, got, MENU_MAX_ROWS);
	ck(reaches(rows, got, k, "Controls") && reaches(rows, got, k, "Sort By") &&
	   reaches(rows, got, k, "Rescan Folder") && !reaches(rows, got, k, "Display") &&
	   !reaches(rows, got, k, "Rewind") && !reaches(rows, got, k, "Get Box Art") &&
	   !reaches(rows, got, k, "Overlay") && !reaches(rows, got, k, "Shader") &&
	   !reaches(rows, got, k, "Crop Overscan") && reaches(rows, got, k, "Performance") &&
	   reaches(rows, got, k, "Controls Layout"),
	   "Ports: Controls, Sort By, Performance, Rescan Folder and Controls Layout, none of the emulator's rows");
	{
		int i, at = -1;

		for (i = 0; i < n; i++) if (rows[i].id == MENU_ID(SM_LAYOUT)) at = i;
		ck(at >= 0 && !strcmp(val(&rows[at]), "Xbox") && rows[at].cycles,
		   "Controls Layout by its id, Xbox unless set, left and right going round");
		u.layout = "Nintendo";
		n = sys_menu_build(&u, rows, &b, &heading);
		for (i = 0, at = -1; i < n; i++) if (rows[i].id == MENU_ID(SM_LAYOUT)) at = i;
		ck(at >= 0 && !strcmp(val(&rows[at]), "Nintendo"), "Controls Layout says what is set");
		u.layout = NULL;
	}
	u.ports = false; u.sys_name = "NES"; u.sys_core = "nestopia"; u.shader = NULL; u.overscan = NULL;

	memset(&u, 0, sizeof u);
	u.ss_have = true;   /* the full menu; its hiding is checked on its own */
	u.name_speed = "Normal";
	u.list_view = "Normal";
	u.wifi = WIFI_OFF;
	n = sys_menu_build(&u, rows, &b, &heading);
	k = reachable(rows, n, got, MENU_MAX_ROWS);

	printf("TortOS menu offline, what the cursor can reach:\n");
	/* No network needed to pair a headset, so it stays reachable offline -
	 * unlike the three rows above, which do need one. */
	ck(holds_id(&u, got, k, PM_NETPAGE), "Wi-Fi & Bluetooth is reachable with no network");
	ck(!holds_id(&u, got, k, PM_XFER), "OTH is skipped with no network");
	u.page = MP_GAMES;
	n = sys_menu_build(&u, rows, &b, &heading);
	k = reachable(rows, n, got, MENU_MAX_ROWS);
	ck(!holds_id(&u, got, k, PM_SCRAPE), "Get Box Art is skipped with no network");
	u.page = MP_MAIN;
	n = sys_menu_build(&u, rows, &b, &heading);
	k = reachable(rows, n, got, MENU_MAX_ROWS);
	ck(holds_id(&u, got, k, PM_SYSPAGE), "System Settings is reachable offline");
	ck(holds_id(&u, got, k, PM_HELP), "Help, with About, is reachable");
	/* Play Time reads what is already stored and asks nothing of the network,
	 * so it stays reachable when everything else is grayed out. */
	ck(holds_id(&u, got, k, PM_STATS), "Play Time is reachable offline");
}

/* The row for `id` in a build. Rows come out in list order with the hidden
 * ones left out, so an enum index is only a position while nothing above it is
 * hidden; this asks the list which row is which. A row not shown reads as a
 * blank one, which says nothing and so cannot pass a check by accident. */
static const menu_row *by_id(const sys_ui *u, const menu_row *rows, int n, pm_row id)
{
	static const menu_row none;
	static menu_row page[MENU_MAX_ROWS];
	static menu_bufs pb;
	pm_row ids[PM_ROWS];
	int k, cnt = sys_menu_tortos_rows(u, ids);

	for (k = 0; k < cnt && k < n; k++)
		if (ids[k] == id) return &rows[k];
	/* ChaOS: a row on another page: looked for on each, as a player would */
	if (!u->games) {
		int p;

		for (p = 0; p < MP_COUNT; p++) {
			sys_ui v = *u;
			const char *h;
			int m;

			v.page = (menu_page)p;
			m = sys_menu_build(&v, page, &pb, &h);
			cnt = sys_menu_tortos_rows(&v, ids);
			for (k = 0; k < cnt && k < m; k++)
				if (ids[k] == id) return &page[k];
		}
	}
	return &none;
}

static bool has_label(const menu_row *rows, int n, const char *label)
{
	int i;

	for (i = 0; i < n; i++)
		if (rows[i].label && !strcmp(rows[i].label, label)) return true;   /* a rule has none */
	return false;
}

/* ChaOS: THE MENU'S PAGES, IN EVERY STATE THE MENU CAN BE IN (the maintainer,
 * 2027-01-02: what belongs together, together, and no long lists). Each row a device
 * has is on one page, once; each page has one row that opens it, on a page that can
 * itself be reached; none is a page for a single row, or longer than MENU_PAGE_MOST;
 * and every row says what it does. */
static void pages_ck(void)
{
	static const char *const SAY[1] = { "On" };
	bool steady = true, once = true, reached = true, no_lone = true, short_ = true, told = true, same = true;
	int st, p, i, k, most = 0;

	printf("the menu's pages, in every state:\n");
	for (st = 0; st < 1 << 12; st++) {
		int seen[PM_ROWS] = { 0 }, rows_on[MP_COUNT] = { 0 }, opened[MP_COUNT] = { 1 };
		sys_ui u;

		memset(&u, 0, sizeof u);
		u.no_wifi = st & 1; u.no_bt = st & 2; u.cable_xfer = st & 4; u.ss_have = st & 8; u.pm_have = st & 16;
		u.name_speed = st & 32 ? SAY[0] : NULL;
		u.list_view = st & 64 ? st & 128 ? "Normal" : "List" : NULL;
		u.top_usb = st & 256 ? SAY[0] : NULL;
		u.glow = st & 512 ? "100%" : NULL;
		u.lights = st & 1024 ? SAY[0] : NULL;
		u.sticks = st & 2048; u.home_key = st & 2048 ? "Go Home" : NULL; u.home_hint = "x";
		for (p = 0; p < MP_COUNT; p++) {
			pm_row ids[PM_ROWS];
			menu_row rows[MENU_MAX_ROWS];
			menu_bufs b;
			const char *h;

			u.page = (menu_page)p;
			k = sys_menu_tortos_rows(&u, ids);
			if (sys_menu_build(&u, rows, &b, &h) != k) same = false;
			rows_on[p] = k;
			if (k > most) most = k;
			if (k > MENU_PAGE_MOST) { short_ = false; if (st == 0xfff) printf("  %s: %d rows\n", h, k); }
			for (i = 0; i < k; i++) {
				menu_page o = sys_menu_page_opened(ids[i]);

				seen[ids[i]]++;
				if (rows[i].id != MENU_ID(ids[i])) same = false;
				if (!rows[i].hint || !rows[i].hint[0]) { told = false; printf("  %s says nothing\n", rows[i].label); }
				if (o == MP_COUNT) continue;
				opened[o]++;
				if (!rows[i].opens || strcmp(rows[i].label, sys_menu_page_name(o))) told = false;
				if (o <= (menu_page)p) reached = false;      /* (pages open downwards, so each is reached from the first) */
			}
		}
		for (i = 0; i < PM_ROWS; i++) if (seen[i] > 1) once = false;
		/* what every device has, wherever it ended up */
		if (!seen[PM_STATS] || !seen[PM_THEME] || !seen[PM_WALLPAPER] || !seen[PM_CRT] || !seen[PM_AUDIO] || !seen[PM_CLOCK] ||
		    !seen[PM_SLEEP] || !seen[PM_ABOUT] || !seen[PM_GBSORT] || !seen[PM_SHELF_MUSE] || !seen[PM_SCRTEST] ||
		    seen[PM_GLOW] != (u.glow != NULL) || seen[PM_LIGHTS] != (u.lights != NULL) || seen[PM_STICKS] != u.sticks ||
		    seen[PM_TOPUSB] != (u.top_usb != NULL) || seen[PM_SS] != (u.ss_have && !u.no_wifi) ||
		    seen[PM_PORTS] != (!u.pm_have && !u.no_wifi) || seen[PM_BT] != !u.no_bt) once = false;
		for (p = 1; p < MP_COUNT; p++) {
			if (opened[p] != (rows_on[p] > 0)) reached = false;
			if (rows_on[p] == 1 && p != MP_NET && p != MP_GAMES) no_lone = false;
		}
	}
	/* A setting changed moves no row of the page it is on (the maintainer, 2027-01-02) */
	for (st = 0; st < 2; st++) {
		static const struct { bool games, look; menu_page p; } ON[] = { { .p = MP_THEME }, { .p = MP_SHELVES }, { true, true, MP_MAIN } };
		sys_ui u;
		menu_row rows[2][MENU_MAX_ROWS];
		menu_bufs b;
		const char *h;
		int n[2], w;

		for (p = 0; p < 3; p++) {
			for (w = 0; w < 2; w++) {
				memset(&u, 0, sizeof u);
				u.games = ON[p].games; u.look_page = ON[p].look; u.page = ON[p].p;
				u.sys_name = "NES"; u.sys_core = "x"; u.shader = "On"; u.shape = "TV"; u.overscan = st ? "Off" : NULL;
				u.name_speed = w ? "Fast" : NULL; u.list_view = w ? "Normal" : "List"; u.shape_rests = !w; u.no_overlays = !w;
				n[w] = sys_menu_build(&u, rows[w], &b, &h);
			}
			for (i = 0; n[0] == n[1] && i < n[0]; i++) if (rows[0][i].id != rows[1][i].id) steady = false;
			if (n[0] != n[1]) steady = false;
		}
	}
	ck(steady, "a setting changed adds no row to its page and takes none away");
	ck(once, "each row a device has is on one page, once");
	ck(reached, "each page has one row that opens it, and is reached from the first");
	ck(no_lone, "no page for a single row (but Wi-Fi & Bluetooth's and Games' own)");
	ck(short_, "no long lists");
	printf("       %d rows at most on a page\n", most);
	ck(told, "every row says what it does, and one that opens a page is called what the page is");
	ck(same, "and what is drawn is what the keys act on");
}

/* A device with no radio at all, which is not the same as one whose radio is
 * off. Off keeps every row and says "needs Wi-Fi", because turning it on is
 * the fix; with no radio there is no fix, so the rows go. And a device that
 * has both radios, which is the Brick, must get every row in today's order,
 * or the build and the key handler would be reading two different menus. */
static void radio_less(void)
{
	sys_ui u;
	menu_bufs b;
	menu_row rows[MENU_MAX_ROWS];
	pm_row pm[PM_ROWS];
	sm_row sm[SM_ROWS];
	sm_muse_row mu[SM_MUSE_ROWS];
	const char *heading;
	int n, k, i;
	bool ok;

	memset(&u, 0, sizeof u);
	u.ss_have = true;   /* the full menu; its hiding is checked on its own */
	u.name_speed = "Normal";
	u.list_view = "Normal";
	u.wifi = WIFI_OFF;
	u.cards = "Plain Jane";
	u.cards_dir = "Horizontal";
	u.menu_color = "ChaOS Orange";
	u.glass = "Off";
	u.glow = "100%";
	u.wallpaper = "Off";
	u.shader = "On";
	printf("a device with both radios:\n");
	k = sys_menu_tortos_rows(&u, pm);
	for (i = 1, ok = true; i < k; i++) if (pm[i] <= pm[i - 1]) ok = false;
	/* The top level, in the enum's order, with the Appearance rows on their page
	 * and Appearance in their place */
	ck(k == TOP_ROWS && ok, "every TortOS row, in the enum's order");
	u.overscan = "Off";
	u.shape = "TV";      /* ChaOS: Aspect Shape, NES and SNES at Aspect */
	k = sys_menu_system_rows(&u, sm);
	for (i = 1, ok = true; i < k; i++) if (sm[i] <= sm[i - 1]) ok = false;
	ck(k == SM_ROWS - 2 - 5 && ok, "every system row, in the enum's order (Controls Layout is Ports', Left Stick as D-Pad PICO-8's), Display in place of its five");
	u.look_page = true;
	k = sys_menu_system_rows(&u, sm);
	ck(k == 5 && sm[0] == SM_DISPLAY && sm[4] == SM_OVERSCAN, "and the five on its page");
	u.look_page = false;

	/* ChaOS: Get PortMaster until it is installed, then not */
	{
		pm_row ids2[PM_ROWS];
		int had, j, found = 0;

		u.page = MP_GAMES;
		had = sys_menu_tortos_rows(&u, ids2);

		for (j = 0; j < had; j++) if (ids2[j] == PM_PORTS) found = 1;
		ck(found, "Get PortMaster is there before it is installed");
		u.pm_have = true;
		k = sys_menu_tortos_rows(&u, ids2);
		for (j = 0, found = 0; j < k; j++) if (ids2[j] == PM_PORTS) found = 1;
		ck(!found && k == had - 1, "and gone once it is");
		u.pm_have = false;
		u.page = MP_MAIN;
	}
	u.no_wifi = true;
	u.no_bt = true;
	n = sys_menu_build(&u, rows, &b, &heading);
	k = sys_menu_tortos_rows(&u, pm);
	printf("ChaOS menu, no radio at all:\n");
	ck(n == k && n == TOP_ROWS - 3, "three rows fewer (the transfer, Wi-Fi & Bluetooth, Updates), and the build agrees with the list");
	{
		sys_ui g = u;
		menu_row gr[MENU_MAX_ROWS];
		menu_bufs gb;
		const char *gh;
		int gn;

		g.page = MP_GAMES;
		gn = sys_menu_build(&g, gr, &gb, &gh);
		ck(gn == 1 && has_label(gr, gn, "Organize Games"), "Games keeps Organize Games, which needs none, and no Box Art, sign-ins or downloads");
	}
	ck(!has_label(rows, n, "Wi-Fi") && !has_label(rows, n, "Bluetooth"),
	   "no Wi-Fi, no Bluetooth");
	ck(!has_label(rows, n, XFER_NAME_WIFI) && !has_label(rows, n, XFER_NAME_CABLE) &&
	   !has_label(rows, n, "Get Box Art"),
	   "no ChaOS Transfer or ChaOS Wire, no Box Art");
	ck(!has_label(rows, n, "RetroAchievements") && !has_label(rows, n, "ScreenScraper"),
	   "and no sign-ins");
	ck(!has_label(rows, n, "Updates"), "and no Updates, which come over Wi-Fi");
	ck(has_label(rows, n, "System Settings") && has_label(rows, n, "Play Time") &&
	   has_label(rows, n, "Help") &&
	   !has_label(rows, n, "Wi-Fi & Bluetooth"),
	   "the rest is all there, System Settings with it, and no Wi-Fi & Bluetooth page");
	u.page = MP_SYSTEM;
	n = sys_menu_build(&u, rows, &b, &heading);
	ck(has_label(rows, n, "Sound") && has_label(rows, n, "Clock & Battery") && has_label(rows, n, "Auto Power Off") &&
	   has_label(rows, n, "Notifications") && has_label(rows, n, "Hardware Test") && !has_label(rows, n, "Update Available Dot") &&
	   !has_label(rows, n, "Battery Warnings") && !strcmp(heading, "System Settings"),
	   "System Settings holds the sound, the clock, the notifications and the power");
	u.page = MP_MAIN;
	n = sys_menu_build(&u, rows, &b, &heading);
	k = sys_menu_tortos_rows(&u, pm);
	ck(pm[n - 1] == PM_HELP && !strcmp(rows[n - 1].label, "Help") &&
	   pm[0] == PM_STATS && !strcmp(rows[0].label, "Play Time"),
	   "and the list names the rows the build drew, first to last");

	/* The GKD Pixel 2: no radio, and its files go over the USB cable. */
	u.cable_xfer = true;
	n = sys_menu_build(&u, rows, &b, &heading);
	k = sys_menu_tortos_rows(&u, pm);
	printf("ChaOS menu, no radio, files over the cable:\n");
	ck(n == k && n == TOP_ROWS - 2, "two rows fewer: the transfer row stays");
	for (i = 0; i < k && pm[i] != PM_XFER; i++) { }
	ck(i < k && !strcmp(rows[i].label, XFER_NAME_CABLE),
	   "as ChaOS Wire, where the list says it is");
	ck(i < k && rows[i].live && !rows[i].value, "live, and not asking for Wi-Fi");

	memset(&u, 0, sizeof u);
	u.ss_have = true;   /* the full menu; its hiding is checked on its own */
	u.name_speed = "Normal";
	u.list_view = "Normal";
	u.games = true;
	u.no_wifi = true;
	u.sys_name = "NES"; u.sys_core = "nestopia";
	u.game_count = 3; u.shader = "Off"; u.overscan = "All Sides"; u.shape = "Square Pixels";
	n = sys_menu_build(&u, rows, &b, &heading);
	k = sys_menu_system_rows(&u, sm);
	printf("system menu, no radio at all:\n");
	ck(n == k && n == SM_ROWS - 3 - 5, "Box Art goes and nothing else (and Controls Layout, Ports', and Left Stick as D-Pad, PICO-8's)");
	ck(!has_label(rows, n, "Get Box Art"), "no Box Art");
	ck(sm[n - 1] == SM_RESCAN && !strcmp(rows[n - 1].label, "Rescan Folder"),
	   "Rescan Folder moves up into its place");
	/* ChaOS: Aspect Shape there and not: the row under Display Mode, saying
	 * its choice, and every other row the same by its id */
	u.look_page = true;
	n = sys_menu_build(&u, rows, &b, &heading);
	ck(rows[0].id == MENU_ID(SM_DISPLAY) && rows[1].id == MENU_ID(SM_SHAPE) && !strcmp(rows[1].label, "Aspect Shape") &&
	   !strcmp(val(&rows[1]), "Square Pixels") && rows[1].cycles, "Aspect Shape under Display Mode, saying Square Pixels");
	u.shape = NULL;
	{
		menu_row rows2[MENU_MAX_ROWS];
		int j, n2 = sys_menu_build(&u, rows2, &b, &heading);

		for (i = j = 0, ok = n2 == n - 1; ok && i < n; i++) {
			if (rows[i].id == MENU_ID(SM_SHAPE)) continue;
			if (rows2[j].id != rows[i].id || strcmp(rows2[j].label, rows[i].label)) ok = false;
			j++;
		}
		ck(ok && !has_label(rows2, n2, "Aspect Shape"), "without it, every other row as it was, by its id");
	}

	k = sys_menu_muse_rows(false, true, mu);
	for (i = 0, ok = true; i < k; i++) if (mu[i] == SMM_ART) ok = false;
	ck(ok, "Muse loses Album Art too");
}

/* The bound is the point. An all-dead menu must terminate, not spin. */
static void step_terminates(void)
{
	menu_row dead[3];
	int i;

	for (i = 0; i < 3; i++) dead[i] = (menu_row){ "x", NULL, false };
	printf("a menu with nothing live:\n");
	ck(menu_step_sel(dead, 3, 1, +1) == 1, "forward stays put");
	ck(menu_step_sel(dead, 3, 1, -1) == 1, "backward stays put");
	ck(menu_step_sel(dead, 0, 0, +1) == 0, "an empty menu is survivable");
}

/* Walking down a list and back must end up looking at the top of it again.
 *
 * The list here is the game info screen as a scraped game builds it: Cheevos
 * and Year lead, and neither is a stop for the cursor. On the device on
 * 2026-09-16, one walk down to Favorite scrolled both off the top and nothing
 * afterwards brought them back - the window moved only when the CURSOR would
 * leave it, and no cursor can ever be up there.
 *
 * Walked rather than asserted at one position, because every single frame of
 * that walk was correct on its own. */
static void window_returns(void)
{
	menu_row rows[9];
	int vis = 8, first = 0, sel, i;

	for (i = 0; i < 9; i++) rows[i] = (menu_row){ "row", NULL, false };
	rows[2].live = rows[7].live = rows[8].live = true;   /* Synopsis, art, fav */

	printf("a list whose first two rows cannot be selected:\n");
	sel = menu_step_sel(rows, 9, 0, +1);
	ck(sel == 2, "opens on the first row that can be");
	first = menu_window_first(rows, 9, sel, vis, first);
	ck(first == 0, "and shows the rows above it");

	sel = menu_step_sel(rows, 9, sel, +1);
	first = menu_window_first(rows, 9, sel, vis, first);
	sel = menu_step_sel(rows, 9, sel, +1);
	first = menu_window_first(rows, 9, sel, vis, first);
	ck(sel == 8 && first == 1, "walking to the bottom scrolls the top away");

	sel = menu_step_sel(rows, 9, sel, -1);
	first = menu_window_first(rows, 9, sel, vis, first);
	ck(sel == 7 && first == 1, "one step back does not move the window");

	sel = menu_step_sel(rows, 9, sel, -1);
	first = menu_window_first(rows, 9, sel, vis, first);
	ck(sel == 2 && first == 0, "reaching the top row brings the top back");

	/* The cursor still wins when what is above it cannot fit. */
	for (i = 0; i < 9; i++) rows[i].live = false;
	rows[8].live = true;
	ck(menu_window_first(rows, 9, 8, 4, 0) == 5, "a cursor is never pushed off");
	ck(menu_window_first(rows, 9, 8, 9, 0) == 0, "a list that fits never scrolls");

	/* ChaOS: and below. Appearance ends in a rule and a note no cursor can
	 * reach: on the last row that can be chosen, they come into view. */
	for (i = 0; i < 9; i++) rows[i].live = i < 7;
	ck(menu_window_first(rows, 9, 6, 8, 0) == 1, "the note under the last row comes with it");
	ck(menu_window_first(rows, 9, 5, 8, 1) == 1, "and stays while the cursor is near it");
	ck(menu_window_first(rows, 9, 6, 2, 0) == 6, "but never pushes the cursor off");
}


/* What scrolls, and what is cut short.
 *
 * The rule reads "the row under the cursor, and rows the cursor can never
 * reach" - and it used to infer the second half from `live`, which is right
 * everywhere except the one list that uses `live` for something else. There
 * `live` means EARNED, so a long achievement title scrolled or was cut
 * depending on whether the player had it. Reported from the device
 * 2026-09-16. */
static void what_scrolls(void)
{
	menu_row live_row = { "a long label", "v", true };
	menu_row dead_row = { "a long label", "v", false };

	printf("which rows scroll:\n");
	ck(menu_row_moves(live_row, true, false), "the row under the cursor does");
	ck(!menu_row_moves(live_row, false, false), "one the cursor left does not");
	ck(menu_row_moves(dead_row, false, false),
	   "a row the cursor cannot reach does, having no other way to be read");

	/* A list whose cursor visits every row: `live` is about color there, so
	 * only the cursor decides. */
	ck(menu_row_moves(live_row, true, true), "with visits_all, the cursor still does");
	ck(menu_row_moves(dead_row, true, true), "and an unearned row under it does too");
	ck(!menu_row_moves(dead_row, false, true),
	   "but an unearned row elsewhere is cut like any other");
	ck(!menu_row_moves(live_row, false, true), "exactly like an earned one");
}


/* ---------- the game info screen ------------------------------------------ */

/* Five rows at most: the three that describe the game, then the two that do
 * something about it. The order reversed on 2026-09-17 - it used to lead with
 * what the cursor could act on - so it is asserted rather than assumed, which
 * is also how the old order got pinned and had to be unpinned here.
 *
 * What is NOT here is as deliberate as what is: no File, no Size, no Box Art
 * byte count, no Favorite, which Y does from the shelf, and no Saves, which
 * the carousel shows with the frames themselves. A row is easy to put back by
 * habit. */
static void info_rows(void)
{
	game_info gi;
	menu_row rows[GI_MAX];
	int got[GI_MAX], n, k, i;

	memset(&gi, 0, sizeof gi);
	snprintf(gi.cheevos, sizeof gi.cheevos, "12 of 78");
	gi.has_cheevos = true;
	gi.has_art = true;

	n = gi_rows(rows, &gi, true);
	printf("game info, nothing scraped, art present and a network:\n");
	ck(n == 4, "Cheevos and the art action, then ChaOS's favorite note under a rule");
	ck(!strcmp(rows[3].label, "Y on the shelf: add to Favorites"),
	   "the note says how to favorite it");
	ck(!strcmp(rows[0].label, "RetroAchievements"), "Cheevos leads when nothing describes the game");
	ck(!strcmp(val(&rows[0]), "12 of 78"), "and carries the count");
	ck(rows[0].live, "and opens the set, the way the in-game row does");
	ck(!strcmp(rows[1].label, "Replace Box Art"), "art present offers a replace");
	for (i = 0; i < n; i++) {
		if (!rows[i].label) continue;          /* the rule */
		ck(strcmp(rows[i].label, "File") != 0, "no File row");
		ck(strcmp(rows[i].label, "Size") != 0, "no Size row");
		ck(strcmp(rows[i].label, "Get Box Art") != 0, "no Box Art row");
		ck(strcmp(rows[i].label, "Favorite") != 0, "no Favorite row");
		ck(strcmp(rows[i].label, "Saves") != 0, "no Saves row");
	}
	k = reachable(rows, n, got, GI_MAX);
	ck(k == 2, "two stops: the set and the action");

	gi.has_cheevos = false;
	snprintf(gi.cheevos, sizeof gi.cheevos, "none");
	gi.has_art = false;
	n = gi_rows(rows, &gi, false);
	printf("game info, no set, no art and no network:\n");
	ck(!rows[0].live, "a game with no set has nothing to open");
	ck(!strcmp(rows[1].label, "Get Box Art"), "no art offers a get, not a replace");
	/* ChaOS: open offline too - a screenshot as the cover needs no network,
	 * and the choices inside say which do */
	ck(rows[1].live && !rows[1].value, "and opens offline, saying nothing");
	gi.is_fav = true;
	n = gi_rows(rows, &gi, false);
	ck(!strcmp(rows[n - 1].label, "Y on the shelf: remove from Favorites"),
	   "a favorite's note says how to take it off");
	gi.is_fav = false;
	k = reachable(rows, n, got, GI_MAX);
	ck(k == 1, "the art action is the one thing to choose");

	/* Scraped, which adds the three rows ABOVE Cheevos and nowhere else. The
	 * shapes below are the whole of what a scrape can leave behind. */
	gi.has_cheevos = true;
	snprintf(gi.cheevos, sizeof gi.cheevos, "12 of 78");
	gi.has_art = true;
	gi.scraped = true;
	gi.has_synopsis = true;
	snprintf(gi.year, sizeof gi.year, "1995");
	snprintf(gi.genre, sizeof gi.genre, "Platform,Shoot'em Up");
	/* ChaOS: and its Performance, a game's own or Default, under the action */
	snprintf(gi.perf, sizeof gi.perf, "Default");
	/* and a port's Controls Layout under it (a port's screen: the most rows) */
	snprintf(gi.layout, sizeof gi.layout, "Default");
	n = gi_rows(rows, &gi, true);
	ck(n == GI_MAX - 1, "a port that starts no mapper has no Button Mapping");
	for (k = 0; k < n; k++) if (rows[k].label) ck(strcmp(rows[k].label, "Button Mapping"), "nor anywhere else");
	snprintf(gi.keys, sizeof gi.keys, "Default");
	n = gi_rows(rows, &gi, true);
	printf("game info, scraped with a year, a genre and prose:\n");
	ck(n == GI_MAX, "three rows more than an unscraped game, Performance, Controls Layout and Button Mapping");
	ck(!strcmp(rows[7].label, "Button Mapping") && !strcmp(val(&rows[7]), "Default") && rows[7].live && rows[7].opens && !rows[7].cycles,
	   "Button Mapping last, Default, and A opens it");
	ck(!strcmp(rows[6].label, "Controls Layout") && !strcmp(val(&rows[6]), "Default") && rows[6].cycles,
	   "Controls Layout under Performance, Default, left and right going round");
	ck(!strcmp(rows[5].label, "Performance") && !strcmp(val(&rows[5]), "Default") && rows[5].cycles,
	   "Performance under the action, Default, left and right going round");
	ck(!strcmp(rows[0].label, "Synopsis"), "what the game IS leads");
	ck(rows[0].live, "and opens, because the prose does not fit on a row");
	ck(!strcmp(rows[1].label, "Year") && !strcmp(val(&rows[1]), "1995"),
	   "then when it came out");
	ck(!strcmp(rows[2].label, "Genre") && !strcmp(val(&rows[2]), "Platform,Shoot'em Up"),
	   "then what kind, as the scrape joined it");
	ck(!strcmp(rows[3].label, "RetroAchievements"),
	   "then what there is to shoot for, which is worth seeing before starting");
	ck(!strcmp(rows[4].label, "Replace Box Art"), "and the action last");
	k = reachable(rows, n, got, GI_MAX);
	ck(k == 6, "six stops: the synopsis, the set, the action, Performance, Controls Layout and Button Mapping");
	portkeys_ck();

	gi.has_synopsis = false;
	n = gi_rows(rows, &gi, true);
	printf("game info, scraped with no prose:\n");
	ck(!strcmp(val(&rows[0]), "none"), "Synopsis says none");
	ck(!rows[0].live, "and does nothing, the way the in-game Cheevos row does");

	gi.year[0] = '\0';
	gi.has_synopsis = true;
	n = gi_rows(rows, &gi, true);
	printf("game info, scraped with no year:\n");
	ck(n == GI_MAX - 1, "the Year row is simply absent");
	ck(!strcmp(rows[0].label, "Synopsis"), "and Synopsis still leads");
	ck(!strcmp(rows[1].label, "Genre"), "with the genre where the year was");

	gi.genre[0] = '\0';
	n = gi_rows(rows, &gi, true);
	printf("game info, scraped with neither year nor genre:\n");
	ck(n == GI_MAX - 2, "both are simply absent");
	ck(!strcmp(rows[1].label, "RetroAchievements"), "leaving the prose and the two actions");
}


/* ---------- the in-game menu ---------------------------------------------- */

/* Cheevos is the only row that can be dead, and it is dead exactly when the
 * game has no set. Everything else is always something A does. */
static void ingame_rows(void)
{
	gm_ui u;
	gm_bufs b;
	menu_row rows[GM_SHOWN];
	int got[GM_SHOWN], n, k;

	memset(&u, 0, sizeof u);
	u.shader = "On"; u.overlay = NULL; u.earned = 12; u.total = 40;
	u.shots = 3; u.shot_said = NULL;
	n = gm_rows(&u, rows, &b);

	printf("in-game menu, a game with a set:\n");
	ck(n == GM_SHOWN, "thirteen rows, then a rule and a note");
	ck(!strcmp(rows[GM_SHOT].label, "Take Screenshot") && rows[GM_SHOT].live,
	   "Take Screenshot is always there");
	ck(!strcmp(val(&rows[GM_SHOTS]), "3") && rows[GM_SHOTS].live,
	   "Screenshots counts this game's, and opens them");
	ck(ROW_IS_NOTE(rows[GM_ROWS + 1]) && !strcmp(rows[GM_ROWS + 1].label, "Hold " CTL_PEEK_NAME " to see the game"),
	   "the note names the button that shows the game");
	ck(!strcmp(rows[GM_CONTINUE].label, "Continue"), "Continue leads");
	ck(!strcmp(val(&rows[GM_SHADER]), "On"), "Shader carries its state");
	ck(!strcmp(val(&rows[GM_OVERLAY]), "None"), "Overlay says None with none chosen");
	ck(!strcmp(val(&rows[GM_CHEEVOS]), "12 / 40"), "Cheevos counts the set");
	ck(rows[GM_CHEEVOS].live, "and is reachable");
	ck(!strcmp(rows[GM_CHEATS].label, "Cheats") && !strcmp(val(&rows[GM_CHEATS]), "Off")
	   && rows[GM_CHEATS].opens, "Cheats says Off, and opens");
	k = reachable(rows, n, got, GM_ROWS);
	ck(k == GM_ROWS, "every row is a stop");

	u.cheats_on = 2; u.cheated = true;
	n = gm_rows(&u, rows, &b);
	printf("in-game menu, with cheats on:\n");
	ck(!strcmp(val(&rows[GM_CHEATS]), "2 On"), "Cheats counts those on");
	ck(!strcmp(val(&rows[GM_CHEEVOS]), "Paused") && rows[GM_CHEEVOS].live,
	   "achievements say Paused, and can still be looked at");
	u.cheats_on = 0; u.cheated = false;

	u.earned = 0; u.total = 0; u.shots = 0;
	n = gm_rows(&u, rows, &b);
	printf("in-game menu, a game with no set and no screenshots:\n");
	ck(!strcmp(val(&rows[GM_CHEEVOS]), "none"), "Cheevos says none");
	ck(!rows[GM_CHEEVOS].live, "and does nothing");
	ck(!strcmp(val(&rows[GM_SHOTS]), "none") && !rows[GM_SHOTS].live,
	   "Screenshots says none, and does nothing");
	k = reachable(rows, n, got, GM_ROWS);
	ck(k == GM_ROWS - 2, "so the cursor steps over both");

	u.no_overlays = true;
	n = gm_rows(&u, rows, &b);
	ck(!rows[GM_OVERLAY].live && !rows[GM_OVERLAY].cycles,
	   "no overlay fits the Display Mode: Overlay is dim, with nothing to choose");
	ck(!holds(got, k, GM_SHOTS), "never resting on Screenshots");
	ck(!holds(got, k, GM_CHEEVOS), "and never rests on it");
	ck(holds(got, k, GM_QUIT) && holds(got, k, GM_CONTINUE),
	   "the rows either side of it still work");
}

/* ChaOS: Undo Load and Undo Save, shown only when there is something to undo
 * this game, between Load and the rest (2.8.5-test). Rows shown sometimes are
 * this project's regression: every row after one moves, and a menu that acts
 * by position presses the neighbour. So, in each state the menu can be in -
 * neither, either, both, with the other rows that come and go too - every
 * row left is pressed by its id and must be the row its label says. */
static void ingame_undo_rows(void)
{
	static const char *const want[GM_ROWS] = {
		"Continue", "Save", "Load", "Undo Load", "Undo Save", "Disc",
		"Screenshots", "Take Screenshot", "View Screenshots", "Display", "Display Mode", "Aspect Shape", "Shader", "Overlay",
		"Crop Overscan", "Controls", "Controls", "Left Stick as D-Pad", "ANALOG Button",
		"Options", "Cheats", "RetroAchievements", "Reset", "Quit"
	};
	gm_ui u;
	gm_bufs b;
	menu_row rows[GM_SHOWN];
	int st, i, n;
	bool all_right = true, counts_right = true;
	int longest = 0;

	memset(&u, 0, sizeof u);
	u.shader = "On"; u.earned = 1; u.total = 2; u.shots = 1; u.slot = 3;
	printf("in-game menu, the Undo rows in every state:\n");
	n = gm_rows(&u, rows, &b);
	ck(!strcmp(val(&rows[GM_SAVE]), "Slot 3") && !strcmp(val(&rows[GM_LOAD]), "Slot 3"),
	   "Save and Load show the current slot, the chords' slot");
	for (st = 0; st < 256; st++) {
		bool hide[GM_ROWS] = { false };
		int shown = 0;

		hide[GM_UNDO_LOAD] = st & 1;
		hide[GM_UNDO_SAVE] = st & 2;
		hide[GM_DISC]      = st & 4;    /* the others that come and go */
		hide[GM_CHEATS]    = st & 8;
		hide[GM_STICK]     = st & 16;
		hide[GM_OVERSCAN]  = st & 16;
		/* ChaOS: the ANALOG button, the PlayStation's on a Brick Pro only,
		 * so shown with the stick row or not at all (2026-12-10) */
		hide[GM_ANALOG]    = (st & 16) || (st & 32);
		/* ChaOS: Dreamcast's, and what its game never has (2026-12-24). Its
		 * one stick row is on a Brick too, by the d-pad's name (2026-12-25:
		 * two rows said much the same) */
		hide[GM_OPTIONS] = !(st & 64);
		/* ChaOS: Aspect Shape, NES and SNES at Aspect alone (2026-12-25) */
		hide[GM_SHAPE] = !(st & 128);
		u.stick_swaps = st & 64;
		u.dpad_only = st & 16;
		if (st & 64) hide[GM_STICK] = false;
		if (st & 64)
			hide[GM_DISPLAY] = hide[GM_SHADER] = hide[GM_OVERLAY] = hide[GM_CHEATS] =
			hide[GM_CHEEVOS] = hide[GM_OVERSCAN] = hide[GM_ANALOG] = true;
		/* the menu and its three pages together have every row not hidden,
		 * once; a page has two rows at least, and a way in from the menu */
		{
			int pg, on[GMP_COUNT] = { 0 }, times[GM_ROWS] = { 0 }, opened[GMP_COUNT] = { 1 };

			for (pg = 0; pg < GMP_COUNT; pg++) {
				n = gm_rows(&u, rows, &b);
				n = gm_drop_hidden(rows, n, hide, (gm_page)pg);
				for (i = 0; i < n; i++) {
					int id;
					const char *say;

					if (!rows[i].label || ROW_IS_NOTE(rows[i]) || !rows[i].id) continue;
					id = rows[i].id - 1;      /* MENU_ID's */
					on[pg]++;
					say = id == GM_STICK && u.stick_swaps && u.dpad_only ? "D-Pad as Stick" : id == GM_BUTTONS && pg == GMP_PAD ? "Buttons" : want[id];
					if (id < 0 || id >= GM_ROWS || hide[id] || strcmp(rows[i].label, say)) {
						printf("  state %d: page %d row %d \"%s\" presses %d\n", st, pg, i, rows[i].label, id);
						all_right = false;
					}
					times[id]++;
					if (gm_page_opened((gm_row)id) != GMP_COUNT) {
						if (pg != GMP_MAIN) all_right = false;
						opened[gm_page_opened((gm_row)id)]++;
					}
				}
			}
			for (i = 0; i < GM_ROWS; i++) if (gm_page_opened((gm_row)i) == GMP_COUNT && times[i] != !hide[i]) counts_right = false;
			for (pg = 1; pg < GMP_COUNT; pg++) if (opened[pg] != (on[pg] > 0) || on[pg] == 1) counts_right = false;
			if (on[GMP_MAIN] > longest) longest = on[GMP_MAIN];
			(void)shown;
		}
	}
	ck(all_right, "in all 128 states, every row pressed is the row it says");
	ck(counts_right, "and every row not hidden is there, once, on the menu or a page it opens");
	printf("       %d rows at most on the menu itself\n", longest);
	ck(longest <= 14, "and that is never a long list");
	ck(GM_UNDO_LOAD == GM_LOAD + 1 && GM_UNDO_SAVE == GM_LOAD + 2,
	   "the Undo rows sit under Load");
}

/* The save slots, and the one constant that survived a rename by being written
 * out as a number.
 *
 * The carousel's Auto entry mapped to a hardcoded 9 - MinUI's number for the
 * resume slot. When it was renamed to "auto" on 2026-08-27 every use of the
 * CONSTANT was updated and the literal was missed, so Load -> Auto asked for a
 * `.9.state` that could not exist. Ten days later that turned into a wedged
 * device, because the rejection it caused was misread as a dead emulator.
 *
 * Cheap to assert, and it is the assertion that was missing. */
static void slots(void)
{
	int i;

	printf("save slots:\n");
	ck(gm_slot_at(0) == SLOT_AUTO, "the carousel's first entry is the resume slot");
	ck(gm_slot_at(0) != 9, "and is not MinUI's number for it");
	for (i = 1; i <= GM_SLOTS; i++)
		ck(gm_slot_at(i) == i, "a numbered slot maps to itself");

	/* The resume slot must not collide with one the player can pick, or a
	 * save to the last slot would overwrite the state the exit funnel owns. */
	ck(SLOT_AUTO > GM_SLOTS, "the resume slot is outside the numbered range");
}

/* Where Save lands. A double-tap of A used to overwrite slot 1 every time,
 * which is the slot most likely to hold something wanted. */
static void save_slot(void)
{
	bool have[GM_SLOTS + 1] = { false };
	bool ok;
	int  i;

	printf("which slot Save opens on:\n");
	ck(gm_save_slot(have) == 1, "nothing saved yet: the first slot");

	have[1] = true;
	ck(gm_save_slot(have) == 2, "slot 1 taken: the next empty one");

	have[2] = have[3] = true;
	ck(gm_save_slot(have) == 4, "three taken: still the first empty");

	/* A gap in the middle is where a new save belongs - it is empty, and
	 * nothing is lost by using it. */
	for (i = 1; i <= GM_SLOTS; i++) have[i] = true;
	have[3] = false;
	ck(gm_save_slot(have) == 3, "a freed middle slot is used before any reuse");
	have[3] = true;

	/* An empty last slot is reached the ordinary way, not as the fallback -
	 * the two rules agree here, which is what makes the full case readable. */
	have[GM_SLOTS] = false;
	ck(gm_save_slot(have) == GM_SLOTS, "the last slot, while it is still empty");
	have[GM_SLOTS] = true;

	printf("and when every slot is taken:\n");
	ck(gm_save_slot(have) == GM_SLOTS, "the last slot, so the target never moves");

	/* The case the rule exists for. Slot 1 is where a finished playthrough
	 * or a point-of-no-return save tends to sit, and it is the slot a blind
	 * double-tap used to land on. */
	ck(gm_save_slot(have) != 1, "never slot 1, whatever else is on the card");

	/* Every arrangement of the card, not a sampled few: 64 is small enough to
	 * enumerate, and a rule this cheap has no excuse for an untested corner. */
	printf("and it never aims at Auto:\n");
	for (i = 0, ok = true; i < (1 << GM_SLOTS); i++) {
		int j, got;

		for (j = 1; j <= GM_SLOTS; j++) have[j] = (i >> (j - 1)) & 1;
		got = gm_save_slot(have);
		if (got < 1 || got > GM_SLOTS) ok = false;
	}
	ck(ok, "a numbered slot, for every arrangement of the card");
	ck(SLOT_AUTO > GM_SLOTS, "so the resume slot stays with the exit funnel");
}

/* Card sets. The rules are in cards.h so they can be checked without a
 * renderer, a device or a directory to read. */
static void card_sets(void)
{
	int i, j, ok;

	printf("card sets:\n");
	ck(CARD_SET_COUNT >= 2, "there is something to switch between");
	ck(!strcmp(CARD_SETS[0].id, CARDS_DEFAULT),
	   "the first set is the default one");
	/* Anything that falls back lands on the default set, so that set is the one
	 * that must never leave a card unnamed. */
	ck(CARD_SETS[0].labeled, "the default set's art names its systems");

	for (i = 0, ok = 1; i < CARD_SET_COUNT; i++) {
		/* a drawn set (ChaOS Pixel Names) has no directory, and says so */
		if (!CARD_SETS[i].id[0] || (!CARD_SETS[i].dir[0] && !CARDS_DRAWN(i)) ||
		    !CARD_SETS[i].name[0])
			ok = 0;
		/* The directory goes into a path. A separator in it would build a
		 * path nobody meant. */
		if (strchr(CARD_SETS[i].dir, '/') || strchr(CARD_SETS[i].dir, '\\')) ok = 0;
	}
	ck(ok, "every set has a non-empty id, dir and name, and no separators");
	for (i = 0, ok = 0; i < CARD_SET_COUNT; i++)
		if (!strcmp(CARD_SETS[i].id, "pixel") && CARDS_DRAWN(i) && CARD_SETS[i].labeled &&
		    !strcmp(CARD_SETS[i].name, "ChaOS Pixel Cards") && !CARDS_BIG(i)) ok++;
	ck(ok == 1, "ChaOS Pixel Cards is a drawn set whose cards name their systems");
	for (i = 0, ok = 0; i < CARD_SET_COUNT; i++)
		if (CARDS_BIG(i) && CARDS_DRAWN(i) && CARD_SETS[i].labeled &&
		    !strcmp(CARD_SETS[i].name, "ChaOS Pixel Names")) ok++;
	ck(ok == 1, "ChaOS Pixel Names is the names alone, drawn");

	/* Ids and names must be unique - one is what gets written down and the
	 * other is what gets read off the row. Directories must NOT have to be:
	 * a preset is art and presentation together, so two of them drawing the
	 * same folder a different way is the point, not a mistake. */
	for (i = 0, ok = 1; i < CARD_SET_COUNT; i++)
		for (j = 0; j < i; j++) {
			if (!strcmp(CARD_SETS[i].id, CARD_SETS[j].id)) ok = 0;
			if (!strcmp(CARD_SETS[i].name, CARD_SETS[j].name)) ok = 0;
		}
	ck(ok, "no two sets share an id or a name");
	/* 2026-12-12: Physical Media's media name their systems, so the shelf
	 * didn't; 2026-12-16 (the maintainer): nor Favorites, Recently Played,
	 * Muse and Lore there. Fancy Pants' photographs name nothing, so it
	 * names every one */
	ck(CARD_SETS[cards_index("media")].unnamed && !CARD_SETS[cards_index("media")].labeled &&
	   !CARD_SETS[cards_index("fancy")].unnamed,
	   "Physical Media names no shelf; Fancy Pants names all");

	printf("choosing one by id:\n");
	ck(cards_index("fancy") == 1, "a known id selects its set");
	ck(cards_index("classic") == 0, "so does the default");

	/* The setting outlives the directory. A set that is removed, or a card
	 * written by a build that had one more, must not leave the shelf blank. */
	ck(cards_index("no-such-set") == 0, "an unknown id falls back to the default");
	ck(cards_index("") == 0, "so does an empty one");
	ck(cards_index(NULL) == 0, "and so does none at all");

	printf("which way the shelves run:\n");
	ck(CARD_DIR_COUNT == 3, "three directions");
	/* Both is the two-axis surface, and it runs its systems vertically. A
	 * mode that says otherwise would send the system turn along the axis its
	 * games are already using. */
	ck(CARD_DIRS[2].both && CARD_DIRS[2].vertical,
	   "Both is vertical as well, since systems still run that way");
	ck(!CARD_DIRS[0].both && !CARD_DIRS[1].both,
	   "and it is the only one that merges the two shelves");
	ck(!strcmp(CARD_DIRS[0].id, CARDS_DIR_DEFAULT),
	   "the first is the default one");
	ck(!CARD_DIRS[0].vertical, "which is the horizontal row the shelf has always been");
	ck(CARD_DIRS[1].vertical, "and the other one actually differs");
	ck(cards_dir_index("vertical") == 1, "a known id selects its direction");
	/* Same rule as the themes: the setting outlives what it names. */
	ck(cards_dir_index("sideways") == 0, "an unknown id falls back to horizontal");
	ck(cards_dir_index(NULL) == 0, "and so does none at all");
	ck(cards_dir_step(0, 1) == 1 && cards_dir_step(2, 1) == 0, "stepping wraps");
	ck(cards_dir_step(0, -1) == CARD_DIR_COUNT - 1, "in both directions");

	/* The ChaOS themes leave some directions out. */
	{
		int pix = cards_index("pixel"), big = cards_index("pixelbig");
		int cls = cards_index("classic");
		ck(CARD_DIRS[2].both && cards_dir_allowed(cls, 2) && cards_dir_allowed(cls, 1),
		   "the plain themes keep all three");
		ck(!cards_dir_allowed(pix, 2) && cards_dir_allowed(pix, 1),
		   "Pixel Cards has no Cubic but keeps Vertical");
		ck(!cards_dir_allowed(big, 2) && !cards_dir_allowed(big, 1) && cards_dir_allowed(big, 0),
		   "Pixel Names is Horizontal only");
		ck(cards_dir_step_for(pix, 1, 1) == 0 && cards_dir_step_for(pix, 0, 1) == 1,
		   "stepping on Pixel Cards skips Cubic");
		ck(cards_dir_step_for(big, 0, 1) == 0 && cards_dir_step_for(big, 0, -1) == 0,
		   "Pixel Names has nowhere else to step");
		ck(cards_dir_fit(pix, 2) == 0 && cards_dir_fit(big, 1) == 0 && cards_dir_fit(cls, 2) == 2,
		   "a direction the set cannot show falls back to Horizontal, and no other");
	}

	printf("stepping through them:\n");
	ck(cards_step(0, 1) == 1, "forward");
	ck(cards_step(CARD_SET_COUNT - 1, 1) == 0, "and wraps at the end");
	ck(cards_step(0, -1) == CARD_SET_COUNT - 1, "back wraps too");
	for (i = 0, ok = 1; i < CARD_SET_COUNT; i++) {
		int k = cards_step(i, 1);
		if (k < 0 || k >= CARD_SET_COUNT || k == i) ok = 0;
	}
	ck(ok, "a step always lands on a different, real set");
}

/* ---------- ChaOS: the shader's settings ---------------------------------- */

static void look_rows(void)
{
	look_settings st;
	look_param ps[LP_COUNT];
	char v[32], name[64];
	int n, i;
	bool ok;
	FILE *f;

	printf("shader settings, a Game Boy's as recommended:\n");
	look_recommended(LOOK_GB, &st);
	look_format(&st, LP_GAME_SYSTEM, v, sizeof v);
	ck(st.on && !strcmp(v, "Game Boy"), "on, and Game System reads Game Boy");
	look_format(&st, LP_BACKING_COLOR, v, sizeof v);
	ck(!strcmp(v, "DMG / Pocket"), "the Pocket's backing, named for the DMG and Pocket");
	look_recommended(LOOK_GBC, &st);
	look_format(&st, LP_BACKING_COLOR, v, sizeof v);
	ck(!strcmp(v, "GBC / GBA"), "a Game Boy Color's is the grey, named GBC / GBA");
	look_recommended(LOOK_GBA, &st);
	look_format(&st, LP_GAME_SYSTEM, v, sizeof v);
	ck(!strcmp(v, "GBA"), "a GBA's is the original GBA");
	look_format(&st, LP_BACKING_COLOR, v, sizeof v);
	ck(!strcmp(v, "GBC / GBA"), "with the grey backing");
	ck(st.v[LP_GRID_WIDTH] == 0.30f, "and a Grid line wide enough to show at 4x");
	ck(look_console_of("GBC") == LOOK_GBC && look_shader_of(LOOK_GBC) == LS_PT,
	   "the Game Boys have PT");
	ck(look_shader_of(look_console_of("NES")) == LS_CRT && look_shader_of(look_console_of("SFC")) == LS_CRT &&
	   look_shader_of(look_console_of("MD")) == LS_CRT && look_shader_of(look_console_of("SMS")) == LS_CRT &&
	   look_shader_of(look_console_of("PCE")) == LS_CRT, "the five TV consoles have crt-lottes-fast");
	ck(look_shader_of(look_console_of("GG")) == LS_LCD && look_shader_of(look_console_of("NGP")) == LS_LCD &&
	   look_shader_of(look_console_of("NGPC")) == LS_LCD, "Game Gear and the Neo Geo Pockets have lcd3x");
	ck(look_console_of("FAV") == LOOK_NONE && look_shader_of(LOOK_NONE) == LS_NONE,
	   "anything else has none");
	ck(!strcmp(look_console_name(look_console_of("NGPC")), "ngpc"), "Diatom knows a console by its tag in lower case");

	printf("shader settings, values in words:\n");
	look_format(&st, LP_TRANSPARENCY, v, sizeof v);
	ck(!strcmp(v, "10%"), "a fraction reads as a percent");
	look_format(&st, LP_DARKEN, v, sizeof v);
	ck(!strcmp(v, "Off"), "nothing darkened reads Off");
	st.v[LP_PIXEL_EFFECT] = 1;
	ck(look_step(&st, LP_PIXEL_EFFECT, +1, 5) && st.v[LP_PIXEL_EFFECT] == 0,
	   "a choice goes round, one at a time even held");
	ck(look_set_named(&st, "PT_PIXEL_EFFECT", 2) && st.v[LP_PIXEL_EFFECT] == 1,
	   "LCD Dot, kept by an older ChaOS, comes back as Grid");
	st.v[LP_TRANSPARENCY] = 0.98f;
	look_step(&st, LP_TRANSPARENCY, +1, 5);
	ck(st.v[LP_TRANSPARENCY] == 1.0f, "a number stops at its end");
	ck(!look_step(&st, LP_TRANSPARENCY, +1, 1), "and says nothing changed there");
	st.v[LP_TRANSPARENCY] = 0.10f;
	look_step(&st, LP_TRANSPARENCY, +1, 5);
	look_format(&st, LP_TRANSPARENCY, v, sizeof v);
	ck(!strcmp(v, "15%"), "held, it moves five steps at once");

	printf("shader settings, only the rows that matter:\n");
	st.v[LP_PIXEL_EFFECT] = 1;
	n = look_group_rows(&st, LS_PT, LG_PIXELS, ps);
	ck(n == 4 && ps[0] == LP_PIXEL_EFFECT, "Grid: the effect, gap color and two grid rows");
	for (i = 0, ok = true; i < n; i++) if (ps[i] == LP_DOT_SIZE) ok = false;
	ck(ok, "no LCD Dot rows: it is gone");
	st.any_size = true;
	ck(look_group_rows(&st, LS_PT, LG_PIXELS, ps) == 4,
	   "Aspect or Stretch: the same Pixel Effect rows, as it is drawn there too (2026-12-19)");
	st.any_size = false;
	st.v[LP_PIXEL_EFFECT] = 0;
	ck(look_group_rows(&st, LS_PT, LG_PIXELS, ps) == 1, "Off: only the effect itself");
	st.v[LP_GLARE_AND_SHEEN] = 0;
	ck(look_group_rows(&st, LS_PT, LG_LIGHT, ps) == 1, "glare off: only its switch");
	st.v[LP_GLARE_AND_SHEEN] = 1;
	ck(look_group_rows(&st, LS_PT, LG_LIGHT, ps) == 10, "glare on: its nine settings, ripple size waiting on ripple");
	ck(!look_param_shown(&st, LP_WHITE_LEVEL), "white detection only for a Manual game system");

	printf("crt-lottes-fast and lcd3x, on their own pages:\n");
	look_recommended(LOOK_MD, &st);
	ck(st.v[LP_CRT_CURVATURE] == 0 && st.v[LP_CRT_MASK] == 1 && st.v[LP_CRT_GAMMA] == 2.4f,
	   "a Genesis starts flat, the rest the shader's own defaults");
	n = look_group_rows(&st, LS_CRT, LG_PAGE, ps);
	for (i = 0, ok = true; i < n; i++)
		if (look_params[ps[i]].shader != LS_CRT || ps[i] == LP_CRT_TRINITRON) ok = false;
	ck(n == 7 && ok && ps[6] == LP_CRT_CORNER,
	   "flat: seven rows, the corner one of them (hidden until 2026-12-26), no Trinitron, nothing of PT's");
	st.v[LP_CRT_CURVATURE] = 0.02f;
	ck(look_group_rows(&st, LS_CRT, LG_PAGE, ps) == 8, "curved: all eight");
	st.v[LP_CRT_MASK] = 0;
	ck(look_group_rows(&st, LS_CRT, LG_PAGE, ps) == 7, "no mask: no mask strength");
	ck(look_group_rows(&st, LS_PT, LG_PAGE, ps) == 0, "PT has nothing on its own page");
	look_format(&st, LP_CRT_MASK, v, sizeof v);
	ck(!strcmp(v, "Off"), "the mask reads in words");
	st.v[LP_CRT_MASK] = 3;
	look_format(&st, LP_CRT_MASK, v, sizeof v);
	ck(!strcmp(v, "Shadow Mask"), "the shadow mask by name");
	look_format(&st, LP_CRT_CORNER, v, sizeof v);
	ck(!strcmp(v, "3"), "the corner in whole numbers");
	look_recommended(LOOK_NGP, &st);
	ck(look_group_rows(&st, LS_LCD, LG_PAGE, ps) == 2 && ps[0] == LP_LCD_SCANLINES,
	   "lcd3x: its two settings");
	ck(look_set_named(&st, "brighten_lcd", 7.5f) && st.v[LP_LCD_STRIPES] == 7.5f,
	   "lcd3x's names are read back");
	ok = look_write_cfg("/tmp/menu-check-look.cfg", LOOK_NGP, &st);
	n = 0;
	if (ok && (f = fopen("/tmp/menu-check-look.cfg", "r"))) {
		char line[128];
		bool con = false, pt = false;
		while (fgets(line, sizeof line, f)) {
			if (!strcmp(line, "console = ngp\n")) con = true;
			if (!strncmp(line, "PT_", 3) || !strncmp(line, "MASK", 4)) pt = true;
			if (!strncmp(line, "brighten_", 9)) n++;
		}
		fclose(f);
		ok = con && !pt;
	}
	ck(ok && n == 2, "Diatom gets the console and lcd3x's two, nobody else's");
	ck(!look_write_cfg("/tmp/menu-check-look.cfg", LOOK_NONE, &st), "and no file for a console with none");

	printf("shader settings, what Diatom is sent:\n");
	look_recommended(LOOK_GBC, &st);
	st.on = false;
	ok = look_write_cfg("/tmp/menu-check-look.cfg", LOOK_GBC, &st);
	n = 0;
	if (ok && (f = fopen("/tmp/menu-check-look.cfg", "r"))) {
		char line[128];
		bool con = false, off = false;
		while (fgets(line, sizeof line, f)) {
			if (!strcmp(line, "console = gbc\n")) con = true;
			if (!strcmp(line, "enabled = 0\n")) off = true;
			if (!strncmp(line, "PT_", 3)) n++;
		}
		fclose(f);
		ok = con && off;
	}
	ck(ok && n == LP_CRT_MASK, "the console, off, and every PT parameter by name");
	ck(look_set_named(&st, "PT_DOT_SIZE", 5.0f) && st.v[LP_DOT_SIZE] == 0.9f,
	   "a stored value is read back within range");
	ck(!look_set_named(&st, "PT_NO_SUCH", 1.0f), "and an unknown name is refused");

	printf("a Game Boy drawn with lcd3x:\n");
	look_recommended(LOOK_GB, &st);
	look_step(&st, LP_PT_STYLE, +1, 1);
	ck(look_active_shader(LOOK_GB, &st) == LS_LCD && !strcmp(look_style_name(LOOK_GB, &st), "lcd3x"),
	   "Style lcd3x draws with lcd3x and says so");
	ck(look_param_kept(LOOK_GB, LP_LCD_SCANLINES) && look_param_kept(LOOK_GB, LP_PT_STYLE) &&
	   !look_param_kept(LOOK_GB, LP_CRT_MASK) && !look_param_kept(LOOK_NGP, LP_PT_STYLE),
	   "lcd3x's settings are kept for a Game Boy, and nobody's else");
	ok = look_write_cfg("/tmp/menu-check-look.cfg", LOOK_GB, &st);
	n = 0;
	if (ok && (f = fopen("/tmp/menu-check-look.cfg", "r"))) {
		char line[128];
		bool sty = false, pt = false;
		while (fgets(line, sizeof line, f)) {
			if (!strcmp(line, "style = lcd3x\n")) sty = true;
			if (!strncmp(line, "PT_", 3) || !strncmp(line, "pt_", 3)) pt = true;
			if (!strncmp(line, "brighten_", 9)) n++;
		}
		fclose(f);
		ok = sty && !pt;
	}
	ck(ok && n == 2, "Diatom gets style = lcd3x and lcd3x's two, none of PT's");

	/* ChaOS: the styles (2026-12-26): each console's list, what Diatom is
	 * told, and only the chosen one's settings sent. The numbers are kept on
	 * players' cards: a style's never changes. */
	printf("each console's styles:\n");
	{
		static const struct { look_console c; const char *names[7]; const char *sent[7]; } S[] = {
			{ LOOK_SFC, { "crt-lottes-fast", "Scanlines", "Soft CRT", "Bright CRT", "Smooth", "Sharp Pixels" },
			            { "crt", "scanlines", "softcrt", "brightcrt", "smooth", "sharp" } },
			{ LOOK_GBA, { "PT SkyWalker541", "lcd3x", "LCD Grid", "Dot", "Sharp Pixels", "Reflective LCD" },
			            { "pt", "lcd3x", "lcdgrid", "dot", "sharp", "reflective" } },
			{ LOOK_GG,  { "lcd3x", "LCD Grid", "Dot", "Sharp Pixels", "Reflective LCD" }, { "lcd3x", "lcdgrid", "dot", "sharp", "reflective" } },
		};
		unsigned a;
		int k;

		for (a = 0; a < 3; a++) {
			look_param sp = look_style_param(S[a].c);
			look_recommended(S[a].c, &st);
			ck(st.v[sp] == 0, "a console starts with its own shader");
			for (k = 0; S[a].names[k]; k++) {
				char want[40], line[128];
				bool sty = false, others = false;

				st.v[sp] = (float)k;
				snprintf(want, sizeof want, "style = %s\n", S[a].sent[k]);
				if (look_write_cfg("/tmp/menu-check-look.cfg", S[a].c, &st) && (f = fopen("/tmp/menu-check-look.cfg", "r"))) {
					while (fgets(line, sizeof line, f)) {
						char *eq = strstr(line, " = ");
						if (!strcmp(line, want)) sty = true;
						if (!eq || line[0] == '#') continue;
						*eq = 0;
						for (i = 0; i < LP_COUNT; i++)
							if (!strcmp(look_params[i].name, line) && strcmp(line, "style") &&
							    look_params[i].shader != look_active_shader(S[a].c, &st)) others = true;
					}
					fclose(f);
				}
				ck(sty && !others && !strcmp(look_style_name(S[a].c, &st), S[a].names[k]) &&
				   look_param_hint(&st, sp)[0], S[a].names[k]);
			}
			ck(k == (int)look_params[sp].max + 1 && !look_params[sp].words[k], "and no more");
			st.v[sp] = 99;
			ck(!strcmp(look_style_name(S[a].c, &st), S[a].names[0]), "a number no style has is the first");
		}
		ck(look_style_param(LOOK_NONE) == LP_COUNT, "a console with no shader has no styles");
		for (i = 0, ok = true; i < LP_COUNT; i++)
			for (k = i + 1; k < LP_COUNT; k++) if (!strcmp(look_params[i].name, look_params[k].name)) ok = false;
		ck(ok, "no two settings are kept under one name");
	}

	/* PT at every Display Mode (the maintainer, 2026-12-19): Diatom 0.9.32
	 * draws its Grid and LCD Dot at any scale, so PT is drawn and named at
	 * Aspect and Stretch as at Integer, and Diatom is sent PT. (2026-12-10
	 * to 12-19, lcd3x stood in for it there.) */
	printf("PT at Integer, Aspect and Stretch:\n");
	{
		static const look_console GBS[] = { LOOK_GB, LOOK_GBC, LOOK_GBA };
		int g, k;

		for (g = 0, ok = true; g < 3; g++)
			for (k = 0; k < 2; k++) {
				bool sty = false, pt = false;

				look_recommended(GBS[g], &st);
				st.any_size = k;
				if (look_active_shader(GBS[g], &st) != LS_PT ||
				    strcmp(look_style_name(GBS[g], &st), "PT SkyWalker541")) ok = false;
				if (!look_param_shown(&st, LP_PIXEL_EFFECT)) ok = false;   /* Pixel Effect offered */
				if (look_write_cfg("/tmp/menu-check-look.cfg", GBS[g], &st) &&
				    (f = fopen("/tmp/menu-check-look.cfg", "r"))) {
					char line[128];
					while (fgets(line, sizeof line, f)) {
						if (!strcmp(line, "style = pt\n")) sty = true;
						if (!strncmp(line, "PT_PIXEL_EFFECT", 15)) pt = true;
					}
					fclose(f);
				}
				if (!sty || !pt) ok = false;
			}
		ck(ok, "Game Boy, Color and Advance: PT drawn, named and sent, its Pixel Effect offered, at every scale");
		look_recommended(LOOK_MD, &st);
		st.any_size = true;
		ck(look_active_shader(LOOK_MD, &st) == LS_CRT, "a CRT console is drawn as chosen at any size");
		look_recommended(LOOK_NGP, &st);
		st.any_size = true;
		ck(look_active_shader(LOOK_NGP, &st) == LS_LCD, "and an lcd3x console too");
	}
	look_overlay_label("/mnt/SDCARD/Overlays/Game Boy/Clean Frame.png", name, sizeof name);
	ck(!strcmp(name, "Clean Frame"), "an overlay is called by its file's name");
}

/* ChaOS: more networks than the list holds: the strongest are kept, in the
 * order of strength, whatever order scan_results gave them (the separate
 * review, 2026-12-10: the first 24 were kept, and the player's own could be
 * left out) */
static void parse_keeps_strongest(void)
{
	static char text[8192];
	wifi_net got[WIFI_MAX_NETS];
	int i, n, len = 0, own = 0;

	len += snprintf(text + len, sizeof text - len, "bssid / frequency / signal level / flags / ssid\n");
	for (i = 0; i < 30; i++)          /* 30 weak ones first */
		len += snprintf(text + len, sizeof text - len,
		                "00:00:00:00:01:%02d\t2412\t-%d\t[WPA2-PSK-CCMP][ESS]\tweak%d\n", i, 80 + i % 10, i);
	len += snprintf(text + len, sizeof text - len,
	                "00:00:00:00:02:00\t2437\t-40\t[WPA2-PSK-CCMP][ESS]\tours\n");
	n = wifi_parse_results(text, got, WIFI_MAX_NETS);
	ck(n == WIFI_MAX_NETS, "the list isn't full");
	for (i = 0; i < n; i++) if (!strcmp(got[i].ssid, "ours")) own = 1;
	ck(own, "the strongest network, heard last, was left out");
	ck(n > 0 && !strcmp(got[0].ssid, "ours"), "the strongest isn't first");
	for (i = 1; i < n; i++) ck(got[i - 1].signal >= got[i].signal, "the list isn't strongest first");
}

/* ChaOS: menu.h's cursor hooks, as main.c's menu runner keeps them: the test
 * says where the cursor is and reads where a build put it */
static int t_cursor_id = -1, t_goto = -99;
int  menu_cursor_id(void) { return t_cursor_id; }
void menu_cursor_to(int id) { t_goto = id; }

/* ChaOS: the Wi-Fi list landing in another order kept the cursor's row, so
 * it sat on another network, and A joined that one (the separate review,
 * 2026-12-10): it follows its network now, or goes to the switch */
static void wifi_cursor_follows(void)
{
	wifi_ui w;
	menu_row rows[64];
	const char *heading;

	memset(&w, 0, sizeof w);
	w.on = true;
	w.n = 2;
	snprintf(w.nets[0].ssid, sizeof w.nets[0].ssid, "Home");
	snprintf(w.nets[1].ssid, sizeof w.nets[1].ssid, "Cafe");
	t_cursor_id = 1;                       /* on Cafe */
	(void)wifi_build(&w, rows, 64, &heading);
	ck(!strcmp(w.cur_ssid, "Cafe"), "the cursor's network isn't noted");
	/* the list comes back in another order, with a newcomer first */
	w.n = 3;
	snprintf(w.nets[0].ssid, sizeof w.nets[0].ssid, "Strong");
	snprintf(w.nets[1].ssid, sizeof w.nets[1].ssid, "Cafe");
	snprintf(w.nets[2].ssid, sizeof w.nets[2].ssid, "Home");
	snprintf(w.nets[1].ssid, sizeof w.nets[1].ssid, "Home");
	snprintf(w.nets[2].ssid, sizeof w.nets[2].ssid, "Cafe");
	w.gen++;
	t_goto = -99;
	(void)wifi_build(&w, rows, 64, &heading);
	ck(t_goto == 2, "a list in another order didn't put the cursor back on its network");
	/* the cursor's network not listed now (a rescan lists the saved ones
	 * first): on the nearest network, held there, never the switch, where the
	 * next A turns Wi-Fi off (the separate review, 2026-12-10); and back on
	 * its own when the scan lands with it */
	t_cursor_id = 2;                       /* on Cafe */
	(void)wifi_build(&w, rows, 64, &heading);
	w.n = 1;                               /* only "Strong" listed */
	w.gen++;
	t_goto = -99;
	(void)wifi_build(&w, rows, 64, &heading);
	ck(t_goto == 0, "a network not listed put the cursor anywhere but the nearest network");
	ck(t_goto != WIFI_ROW_SWITCH, "a network not listed put the cursor on the switch");
	t_cursor_id = 0;                       /* the runner put it there */
	(void)wifi_build(&w, rows, 64, &heading);
	ck(!strcmp(w.cur_ssid, "Cafe"), "held on a neighbour, its own network was forgotten");
	w.n = 3;                               /* the scan lands: Cafe again */
	snprintf(w.nets[1].ssid, sizeof w.nets[1].ssid, "Cafe");
	snprintf(w.nets[2].ssid, sizeof w.nets[2].ssid, "Home");
	w.gen++;
	t_goto = -99;
	(void)wifi_build(&w, rows, 64, &heading);
	ck(t_goto == 1, "the scan landed with its network and the cursor didn't go back to it");
	/* on the switch, it stays on the switch */
	t_cursor_id = WIFI_ROW_SWITCH;
	(void)wifi_build(&w, rows, 64, &heading);
	w.gen++;
	t_goto = -99;
	(void)wifi_build(&w, rows, 64, &heading);
	ck(t_goto == WIFI_ROW_SWITCH, "a cursor on the switch was moved off it");
	/* nothing changed: the cursor isn't moved */
	t_goto = -99;
	(void)wifi_build(&w, rows, 64, &heading);
	ck(t_goto == -99, "an unchanged list moved the cursor");
	t_cursor_id = -1;
}

/* ChaOS: Wi-Fi switched on showed the saved networks, then an empty list
 * until the screen was left and opened again (the maintainer, 2026-12-10):
 * the supplicant's own scan had turned the screen's away busy, and
 * scan_results' heading alone was counted as a network and "settled". */
static void scan_settles_on_networks(void)
{
	static const char head[] = "bssid / frequency / signal level / flags / ssid\n";
	static const char two[] =
		"bssid / frequency / signal level / flags / ssid\n"
		"00:00:00:00:00:01\t2412\t-50\t[WPA2-PSK-CCMP][ESS]\tone\n"
		"00:00:00:00:00:02\t2437\t-70\t[ESS]\ttwo\n";
	wifi_settle st = { -1, 0, 0 };
	int i, done = 0;

	ck(wifi_scan_networks(head) == 0, "scan_results' heading is no network");
	ck(wifi_scan_networks("") == 0, "nothing is no network");
	ck(wifi_scan_networks(two) == 2, "two networks are two");
	ck(wifi_scan_networks("bssid / frequency\n00:00:00:00:00:01\t2412\t-50\t[ESS]\tx") == 1,
	   "a last line with no newline counts");
	/* nothing heard: still scanning until the cap, the ninth look */
	for (i = 1; i <= 9 && !done; i++) {
		done = wifi_scan_settle(&st, wifi_scan_networks(head));
		if (done) ck(i == 9, "a scan that heard nothing settled before the cap");
	}
	ck(done, "a scan that heard nothing never ended");
	/* nothing at first, then the networks: settled on them, not on nothing */
	memset(&st, 0, sizeof st);
	st.last = -1;
	ck(!wifi_scan_settle(&st, 0) && !wifi_scan_settle(&st, 0) && !wifi_scan_settle(&st, 0),
	   "three empty looks settled");
	ck(!wifi_scan_settle(&st, 2), "the first look with networks settled");
	ck(!wifi_scan_settle(&st, 2), "the second settled early");
	ck(wifi_scan_settle(&st, 2), "the same networks three looks running didn't settle");
}

/* ChaOS: which looks are too heavy for Auto's clocks (look.h, look_heavy):
 * PlayStation's crt-lottes-fast, on; not its Scanlines, not off, and no other
 * console yet (2026-12-10) */
static void heavy_looks(void)
{
	look_settings ls;
	look_console c;

	look_recommended(LOOK_PS, &ls);
	ls.on = true;
	ls.v[LP_CRT_STYLE] = 0;
	ck(look_heavy(LOOK_PS, &ls), "PlayStation's crt-lottes-fast isn't heavy");
	ls.v[LP_CRT_STYLE] = 1;
	ck(!look_heavy(LOOK_PS, &ls), "PlayStation's Scanlines is heavy");
	ls.v[LP_CRT_STYLE] = 0;
	ls.on = false;
	ck(!look_heavy(LOOK_PS, &ls), "PlayStation with no shader is heavy");
	for (c = LOOK_NONE; c < LOOK_CONSOLES; c++) {
		if (c == LOOK_PS) continue;
		look_recommended(c, &ls);
		ls.on = true;
		ck(!look_heavy(c, &ls), "a console other than PlayStation is heavy");
	}
	ck(!look_heavy(LOOK_PS, NULL), "no settings is heavy");
}

/* ChaOS: Menu Color: what a card has stored finds its color wherever the list
 * has it now, and every one can be told from the panel (22,24,32) it marks */
static void menu_colors(void)
{
	static const char *const old[] = { "chaos", "cyan", "cream", "lime", "gold", "red", "pink", "purple", "blue" };
	int i, j;

	printf("menu colors:\n");
	for (i = 0; i < (int)(sizeof old / sizeof *old); i++)
		ck(!strcmp(MENU_COLORS[menu_color_index(old[i])].id, old[i]), old[i]);
	ck(!strcmp(MENU_COLORS[menu_color_index("tortos")].id, "cyan"), "a card with TortOS Cyan has ChaOS Cyan");
	ck(menu_color_index("nothing") == 0 && menu_color_index("") == 0, "one not known is ChaOS Orange");
	for (i = 0; i < MENU_COLOR_COUNT; i++) {
		const menu_color *c = &MENU_COLORS[i];
		int light = (int)((c->rgb >> 16) * 3 + (c->rgb >> 8 & 255) * 6 + (c->rgb & 255)) / 10;

		ck(menu_color_index(c->id) == i, "each id once");
		for (j = 0; j < i; j++) ck(strcmp(MENU_COLORS[j].name, c->name) && MENU_COLORS[j].rgb != c->rgb, "each its own");
		ck(light > 90, c->name);
	}
	ck(menu_color_step(MENU_COLOR_COUNT - 1, 1) == 0 && menu_color_step(0, -1) == MENU_COLOR_COUNT - 1, "and round");
}

int main(void)
{
	menu_colors();
	heavy_looks();
	scan_settles_on_networks();
	wifi_cursor_follows();
	parse_keeps_strongest();
	off_state();
	scanning_state();
	scanned_state();
	strength_words();
	respects_max();
	tortos_menu_offline();
	tortos_menu_online();
	wifi_row_wording();
	system_menu();
	auto_off_words();
	cursor_reaches();
	pages_ck();
	radio_less();
	slots();
	save_slot();
	card_sets();
	step_terminates();
	window_returns();
	what_scrolls();
	info_rows();
	ingame_rows();
	ingame_undo_rows();
	look_rows();
	audio_row();
	channels_row();
	if (fails) { printf("\n%d menu check(s) failed\n", fails); return 1; }
	printf("\nok: menus contain what they should\n");
	return 0;
}
