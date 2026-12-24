/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: a screen never waits for Wi-Fi or Bluetooth (src/radio.h).
 *
 * What broke (2.9.0, reported 2026-12-24): MENU asked wpa_cli and
 * bluetoothctl as it was built, so a slow one kept it shut for seconds, and
 * again for every draw of the open menu. Here both are made slow, and every
 * call a drawn frame makes has to come back at once; then the answers have to
 * be right: none from before a change, none lost, a scan's both lists. And
 * src/main.c is read for a screen that asks them itself. */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "../src/bt_menu.h"
#include "../src/radio.h"
#include "../src/wifi_menu.h"

static int bad, checks;
#define OK(c, ...) do { checks++; if (!(c)) { bad++; printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); } } while (0)

int  menu_cursor_id(void) { return -1; }
void menu_cursor_to(int id) { (void)id; }

/* ---- the slow Wi-Fi and Bluetooth ---- */
static _Atomic int wifi_ms, bt_ms, scan_ok = 1, wifi_asks, bt_asks, polls, script;
static _Atomic wifi_state wst = WIFI_CONNECTED;
static _Atomic bt_state bst = BT_READY;
static _Thread_local const _Atomic bool *ending;
void wifi_quit_flag(const _Atomic bool *q) { ending = q; }
void bt_quit_flag(const _Atomic bool *q) { ending = q; }
static void nap(int ms) { while (ms > 0 && !(ending && *ending)) { usleep(10000); ms -= 10; } }

wifi_state wifi_status(char *s, int n, char *ip, int m)
{
	wifi_state was = wst;             /* as it was when asked */

	wifi_asks++;
	nap(wifi_ms);
	if (s && n) snprintf(s, n, "%s", was == WIFI_CONNECTED ? "Home" : "");
	if (ip && m) snprintf(ip, m, "%s", was == WIFI_CONNECTED ? "10.0.0.2" : "");
	return was;
}
static int fill(wifi_net *o, int n)
{
	static const char *NAME[] = { "Attic", "Home", "Cafe" };

	memset(o, 0, sizeof *o * WIFI_MAX_NETS);
	for (int i = 0; i < n; i++) { snprintf(o[i].ssid, sizeof o[i].ssid, "%s", NAME[i]); o[i].known = i < 2; o[i].signal = -50; }
	return n;
}
int  wifi_known(wifi_net *o, int max) { (void)max; nap(wifi_ms); return fill(o, 2); }
bool wifi_scan_start(void) { nap(wifi_ms); polls = 0; return scan_ok; }
int  wifi_scan_poll(void) { return ++polls >= 3; }
int  wifi_scan_take(wifi_net *o, int max) { (void)max; return fill(o, 3); }
bt_state bt_status(void) { bt_state was = bst; bt_asks++; nap(bt_ms); return was; }
bool bt_start_running(const char *p) { (void)p; return script; }
static int phones(bt_device *o, int n)
{
	memset(o, 0, sizeof *o * BT_MAX);
	for (int i = 0; i < n; i++) { snprintf(o[i].name, BT_NAME_MAX, "Headset %d", i); snprintf(o[i].mac, BT_MAC_MAX, "00:00:00:00:00:0%d", i % 10); }
	return n;
}
int bt_bonded(bt_device *o, int max) { (void)max; return phones(o, 1); }
int bt_mark_connected_now(bt_device *l, int n) { nap(bt_ms); if (n) l[0].connected = true; return 1; }
int bt_visible(bt_device *o, int max) { (void)max; nap(bt_ms); return phones(o, 3); }

static double now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
static double worst;
static void took(double t0) { double d = now_ms() - t0; if (d > worst) worst = d; }

static bool wget(radio_wifi *w) { double t = now_ms(); bool k = radio_wifi_get(w, RADIO_AGE_MS); took(t); return k; }
static bool bget(radio_bt *b, bool list) { double t = now_ms(); bool k = radio_bt_get(b, true, list, RADIO_AGE_MS); took(t); return k; }

/* How often `name(` is called on a line, however it is written: a leading
 * space was asked for once, and `if (wifi_status(` went by (the review) */
static int calls(const char *line, const char *name)
{
	size_t len = strlen(name);
	const char *p;
	int n = 0;

	for (p = line; (p = strstr(p, name)); p += len)
		if (p[len] == '(' && (p == line || !(isalnum((unsigned char)p[-1]) || p[-1] == '_'))) n++;
	return n;
}

/* A screen that asks for itself: the calls that run a program, allowed only
 * behind a panel or off any screen */
static void main_c(void)
{
	static const struct { const char *call; int most; } C[] = {
		{ "wifi_status", 3 },         /* a join's own result, the log pack, --wifi */
		{ "bt_status", 0 }, { "bt_visible", 0 }, { "bt_mark_connected_now", 0 },
		{ "bt_bonded", 1 },           /* the log pack */
		{ "wifi_scan_start", 0 }, { "wifi_scan_poll", 0 }, { "wifi_scan_take", 0 },
		{ "wifi_known", 1 },        /* the log pack */
	};
	int n[sizeof C / sizeof *C] = { 0 };
	char line[4096];
	FILE *f = fopen("src/main.c", "r");
	size_t i;

	OK(f != NULL, "src/main.c can't be read");
	while (f && fgets(line, sizeof line, f)) {
		const char *p = line + strspn(line, " \t");

		if (*p == '*' || !strncmp(p, "/*", 2)) continue;
		for (i = 0; i < sizeof C / sizeof *C; i++) n[i] += calls(line, C[i].call);
	}
	if (f) fclose(f);
	for (i = 0; i < sizeof C / sizeof *C; i++)
		OK(n[i] == C[i].most, "main.c calls %s %d times, not %d: a screen asks radio.h",
		   C[i].call, n[i], C[i].most);
}

static int frame(wifi_ui *w, menu_row *rows)
{
	const char *h;
	double t = now_ms();
	int n = wifi_build(w, rows, 64, &h);

	took(t);
	return n;
}

int main(void)
{
	radio_wifi w;
	radio_bt b;
	wifi_ui ui = { 0 };
	menu_row rows[64];
	double t;
	int i, a;

	main_c();
	OK(calls("\tif (wifi_status(a) && !wifi_status(b)) menu_wifi_status(c);", "wifi_status") == 2, "calls miscounts");

	/* before radio_start: in place, as --shot and the other checks need */
	OK(radio_wifi_get(&w, 2000) && w.st == WIFI_CONNECTED, "in place: no answer at once");
	OK(radio_bt_get(&b, true, true, 2000) && b.n == 3, "in place: no list at once");
	radio_scan_start();
	{ wifi_net nt[WIFI_MAX_NETS]; int n = 0, got;
	  OK((got = radio_scan_poll(nt, &n)) == RADIO_SCAN_SAVED && n == 2, "in place: saved first (%d)", got);
	  for (i = 0; i < 9 && (got = radio_scan_poll(nt, &n)) == RADIO_SCAN_NONE; i++) {}
	  OK(got == RADIO_SCAN_DONE && n == 3, "in place: the scan's list (%d)", got); }

	radio_start();
	/* 1: both slow, a menu open for a second and a half: no frame waits */
	wifi_ms = bt_ms = 700;
	radio_wifi_changed(); radio_bt_changed(true, false);
	for (i = 0; i < 150; i++) { wget(&w); bget(&b, false); usleep(10000); }
	OK(radio_wifi_fresh() && w.st == WIFI_CONNECTED && !strcmp(w.ssid, "Home"), "slow Wi-Fi's answer never came");
	OK(b.st == BT_READY && b.n == 1 && b.dev[0].connected, "slow Bluetooth's answer never came");
	OK(worst < 50, "a frame waited %.0f ms for a slow answer", worst);

	/* 2: a slow answer isn't asked for again at once */
	a = wifi_asks;
	for (i = 0; i < 100; i++) { wget(&w); usleep(10000); }
	OK(wifi_asks - a <= 1, "Wi-Fi asked %d times in a second", wifi_asks - a);

	/* 3: and nothing is asked when no screen does (a game) */
	usleep(1700000); a = wifi_asks + bt_asks; usleep(2500000);
	OK(wifi_asks + bt_asks == a, "asked with no screen up");

	/* 4: an answer on its way when something changed is not believed */
	wst = WIFI_CONNECTED; radio_wifi_changed(); usleep(100000);
	wst = WIFI_OFF; radio_wifi_changed();
	OK(!radio_wifi_fresh(), "fresh before the new answer");
	OK(radio_wifi_wait(3000), "the wait never ended");
	wget(&w); OK(w.st == WIFI_OFF, "the answer from before the change was kept");
	bst = BT_READY; radio_bt_changed(true, true); usleep(100000);
	bst = BT_STOPPED; script = 1; radio_bt_changed(true, true);
	OK(radio_bt_wait(3000), "Bluetooth's wait never ended");
	bget(&b, true); OK(b.st == BT_STOPPED && b.starting, "Bluetooth: the answer from before the change");
	/* no waiting past what was asked for */
	bt_ms = 3000; radio_bt_changed(true, true); t = now_ms();
	OK(!radio_bt_wait(150) && now_ms() - t < 400, "a 150 ms wait took %.0f", now_ms() - t);
	/* and Wi-Fi is not held up by Bluetooth */
	wifi_ms = 10; radio_wifi_changed();
	OK(radio_wifi_wait(300), "Wi-Fi waited for Bluetooth");
	bt_ms = 10; bst = BT_READY; script = 0; radio_bt_changed(true, false);
	OK(radio_bt_wait(8000), "Bluetooth never came back");
	/* the bonds alone are not the screen's list */
	OK(!bget(&b, true), "the bonds passed for the whole list");
	for (i = 0; i < 100 && !bget(&b, true); i++) usleep(10000);
	OK(b.listed && b.n == 3, "the whole list never came");

	/* 5: the Wi-Fi screen on a slow supplicant */
	wifi_ms = 300; wst = WIFI_CONNECTED; worst = 0;
	ui.asking = true; radio_wifi_changed();
	i = frame(&ui, rows);
	OK(!strcmp(rows[0].value, "checking") && !rows[0].toggle && i == 3, "the switch says %s before it is known", rows[0].value);
	for (i = 0; i < 400 && !ui.scanned; i++) { frame(&ui, rows); usleep(10000); if (ui.n == 2) a = -7; }
	OK(ui.on && !ui.asking && !strcmp(rows[0].value, "on"), "the switch never said on");
	OK(a == -7, "the saved networks weren't shown while it scanned");
	frame(&ui, rows);
	OK(ui.n == 3 && !ui.scanning, "the scan's networks never came (%d)", ui.n);
	OK(strstr(ui.vals[1], "connected") && !strstr(ui.vals[0], "connected"), "the joined network isn't labeled: %s", ui.vals[1]);
	/* a network lost while the list is up is no longer "connected" */
	wst = WIFI_IDLE;
	for (i = 0; i < 400 && ui.connected; i++) { frame(&ui, rows); usleep(10000); }
	OK(!strstr(ui.vals[1], "connected"), "still says connected");
	/* and joined again by itself */
	wst = WIFI_CONNECTED;
	for (i = 0; i < 400 && !ui.connected; i++) { frame(&ui, rows); usleep(10000); }
	OK(strstr(ui.vals[1], "connected") != NULL, "never says connected again");
	/* the supplicant not answering: the saved ones, and it isn't scanning */
	scan_ok = 0; wifi_begin_scan(&ui);
	for (i = 0; i < 400 && ui.scanning; i++) { frame(&ui, rows); usleep(10000); }
	OK(!ui.scanning && ui.n == 2, "a scan that couldn't start: %d networks", ui.n);
	/* left while it scanned: what it hears later isn't shown */
	scan_ok = 1; wifi_begin_scan(&ui); usleep(50000); radio_scan_stop(); usleep(1500000);
	{ wifi_net nt[WIFI_MAX_NETS]; int n; OK(radio_scan_poll(nt, &n) == RADIO_SCAN_NONE, "a stopped scan answered"); }
	OK(worst < 50, "a frame of the Wi-Fi screen waited %.0f ms", worst);

	/* 6: the Bluetooth screen before its answer */
	{
		bt_ui u = { 0 };

		u.asking = true; u.cursor = -1;
		bt_menu_build(&u, rows, 11, 7);
		OK(!strcmp(rows[0].value, "checking") && !rows[0].live, "Bluetooth says %s before it is known", rows[0].value);
	}

	/* 7: the launcher closing in the middle of both */
	wifi_ms = bt_ms = 20000;
	radio_wifi_changed(); radio_bt_changed(true, false); usleep(100000);
	t = now_ms(); radio_stop();
	OK(now_ms() - t < 400, "closing waited %.0f ms", now_ms() - t);

	if (bad) printf("radio: %d of %d FAILED\n", bad, checks);
	else     printf("radio: %d checks, no screen waits for Wi-Fi or Bluetooth\n", checks);
	return bad != 0;
}
