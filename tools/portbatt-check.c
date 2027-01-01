/* SPDX-License-Identifier: GPL-3.0-or-later */
/* check-portbatt: the battery while a port runs (plat_run_port, src/platform.c,
 * as it is), on a real child: a shell script that saves when it is asked to end.
 *
 * What broke: nothing asked about the battery while a port or PICO-8 ran, so
 * it got no warning and no clean end, and the power chip cut it off
 * (found 2026-12-08). And the same for a game run by plat_run, the emulator
 * run outright when the resident one can't be (the review, 2026-12-08):
 * at empty it is asked to end, saves, and the caller powers off. */
#include "../src/device.h"
#include "../src/platform.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int fails, asked, answer, polls, low_at, empty_at, press_at, press2_at, light = -1;
/* What the clock floor was told, in order: R rests (frozen), G goes on */
static char rests[16];
static void rest(bool on) { size_t n = strlen(rests); if (n + 1 < sizeof rests) { rests[n] = on ? 'R' : 'G'; rests[n + 1] = 0; } }
static char out[] = "/tmp/portbattXXXXXX";

#define CHECK(cond, ...) do { \
	if (!(cond)) { fprintf(stderr, "FAIL: " __VA_ARGS__); fputc('\n', stderr); fails++; } \
} while (0)

/* the device: no buttons, one press of power at `press_at` */
bool device_power_pressed(void) { return false; }
bool device_power_event(bool *down) { if (down) *down = false; return down && ((press_at && polls == press_at) || (press2_at && polls == press2_at)); }
/* ChaOS: MENU + X in the port at polls `shot_at`, and what the panel shows */
static int shot_at, shots, no_fb, lit_off, busy;
void plat_port_opaque_keep(int pid) { (void)pid; }
void device_child_poll(in_state *st) { if (shot_at && polls == shot_at) plat_shot_press(st); }
SDL_Surface *device_fb_frame(void) { return no_fb ? NULL : SDL_CreateRGBSurfaceWithFormat(0, 8, 8, 32, SDL_PIXELFORMAT_XRGB8888); }
static bool on_shot(SDL_Surface *s) { SDL_FreeSurface(s); if (busy) return false; shots++; return true; }
void device_child_grab(bool on) { (void)on; }
bool device_child_held(void) { return false; }
void plat_backlight(bool on) { light = on; lit_off += !on; }
/* ChaOS: mute's keys at polls `mute_at`: applied in the port, at this side's
 * level, and passed to a headset. Only the wish was kept in the first build,
 * so a port played on (the separate review, 2026-12-25) */
static int mute_at, mute_own = -1, told;
bool plat_mute_poll(bool own) { if (!mute_at || polls != mute_at) return false; mute_own = own; return true; }
static void on_volume(void) { told++; }
void plat_volume_nudge(int d) { (void)d; }
void plat_brightness_nudge(int d) { (void)d; }
/* ChaOS: the volume line over the port (2026-12-26): up while its level is
 * shown, and down by itself, at a panel and before the port is ended (up to
 * three seconds, which it stayed up for in the first build) */
static int bar_up, both, note_up;
static int bars, bar_at_ask, bar_polls, vol_at;
bool device_bar(int val, int max, unsigned rgb, int line, int pad)
{
	(void)val; (void)rgb; (void)line; (void)pad;
	if (max > 0 && !bar_up) { bars++; bar_polls = polls; }
	if (max <= 0 && bar_up) { bar_up = 0; bar_polls = polls - bar_polls; }
	else bar_up = max > 0;
	if (bar_up && note_up) both++;
	return max > 0;
}
/* ChaOS: a popup over the port (2026-12-26): "Mute On" said at poll `say_at`,
 * from words kept drawn; up a moment, down by itself, at a panel and before
 * the port is ended; where none can be shown, nothing, then or afterwards */
static int notes, note_ok = 1, say_at, note_from, note_polls, note_at_ask;
static unsigned note_px;
bool device_note_ready(void) { return note_ok; }
unsigned char *notice_pixels(const char *h, const char *b, int *w, int *t)
{
	unsigned char *p = malloc(4);
	*w = *t = 1;
	p[0] = (unsigned char)h[0]; p[1] = (unsigned char)b[1]; p[2] = p[3] = 0;
	return p;
}
bool device_note(const void *px, int w, int h)
{
	(void)w; (void)h;
	if (px && bar_up) both++;
	if (px) { notes++; note_up = 1; note_from = polls; note_px = *(const unsigned char *)px << 8 | ((const unsigned char *)px)[1]; }
	else { note_up = 0; note_polls = polls - note_from; }
	return px != NULL;
}
bool plat_muted(void) { return false; }
int plat_volume_get(void) { return 8; }
int plat_volume_max(void) { return 20; }

static int battery(void)
{
	polls++;
	if (vol_at && polls == vol_at) plat_osd_show(2, 8, 20);
	if (say_at && polls == say_at) plat_osd_say("Mute\nOn");
	return empty_at && polls >= empty_at ? PORT_BATT_EMPTY : low_at && polls >= low_at ? PORT_BATT_LOW : PORT_BATT_OK;
}

static bool by_battery;
static int on_power(void *ctx) { (void)ctx; asked++; bar_at_ask = bar_up; note_at_ask = note_up; by_battery = plat_port_battery_asks; return answer; }

/* One port, lasting `secs` if let be; what it wrote on the way out in *end:
 * 'D' done by itself, 'S' it was asked to end and saved, 0 neither */
static int run(const char *secs, int low, int empty, int press, int ans, char *end)
{
	char script[300];
	char *argv[] = { "/bin/sh", "-c", script, NULL };
	const char *env[] = { NULL };
	int how = -1;
	FILE *f;

	low_at = low; empty_at = empty; press_at = press; answer = ans;
	asked = polls = 0; light = -1; rests[0] = 0;
	unlink(out);
	snprintf(script, sizeof script, "trap 'echo S > %s; exit 0' TERM; i=0; while [ $i -lt %s ]; do sleep 0.1; i=$((i+1)); done; echo D > %s",
	         out, secs, out);
	plat_run_port(argv, env, NULL, &how, on_power, NULL);
	*end = 0;
	if ((f = fopen(out, "r"))) { *end = (char)fgetc(f); fclose(f); }
	return how;
}

/* One game through plat_run, as the fallback runs Diatom: 'D' it ended by
 * itself, 'S' it was asked to end and saved; *off: plat_run_power_pressed */
static void run_game(const char *secs, int empty, char *end, bool *off)
{
	char script[300];
	char *argv[] = { "/bin/sh", "-c", script, NULL };
	const char *env[] = { NULL };
	FILE *f;

	low_at = 0; empty_at = empty; press_at = 0;
	polls = 0;
	unlink(out);
	snprintf(script, sizeof script, "trap 'echo S > %s; exit 0' TERM; i=0; while [ $i -lt %s ]; do sleep 0.1; i=$((i+1)); done; echo D > %s",
	         out, secs, out);
	plat_run(argv, env, NULL);
	*off = plat_run_power_pressed();
	*end = 0;
	if ((f = fopen(out, "r"))) { *end = (char)fgetc(f); fclose(f); }
}

int main(void)
{
	char end;
	int how;

	close(mkstemp(out));
	plat_port_battery_hook = battery;
	how = run("8", 0, 0, 0, 0, &end);
	CHECK(how == PORT_ENDED && end == 'D' && asked == 0, "a good battery changes nothing (%d %c %d)", how, end, asked);
	how = run("100", 0, 8, 0, 0, &end);
	CHECK(how == PORT_BATTERY && end == 'S' && asked == 0, "empty: asked to end, it saves, then power off (%d %c %d)", how, end, asked);
	how = run("15", 4, 0, 0, 0, &end);
	CHECK(how == PORT_ENDED && end == 'D' && asked == 1, "low: asked once, then it goes on (%d %c %d)", how, end, asked);
	how = run("15", 4, 0, 0, -1, &end);
	CHECK(how == PORT_ENDED && end == 'D' && asked == 1 && light != 0,
	      "low with no panel to ask in: it goes on, its screen on (%d %c %d, light %d)", how, end, asked, light);
	how = run("100", 4, 0, 0, 1, &end);
	CHECK(how == PORT_POWER && end == 'S', "low, Power Off (%d %c)", how, end);
	CHECK(by_battery, "and the panel is told the battery opened it");
	how = run("100", 4, 0, 0, 3, &end);
	CHECK(how == PORT_BATTERY && end == 'S', "empty with the panel open (%d %c)", how, end);
	/* power pressed, frozen with its screen off; low after: left as it is */
	how = run("100", 9, 20, 5, -1, &end);
	CHECK(how == PORT_BATTERY && asked == 1 && !by_battery, "low while frozen: no panel over it (%d, asked %d)", how, asked);
	/* a panel nobody asked for, and the buttons */
	CHECK(!port_panel_ready(0, false) && !port_panel_ready(999, false) && port_panel_ready(1000, false), "a second to be seen");
	CHECK(!port_panel_ready(1000, true) && !port_panel_ready(4999, true) && port_panel_ready(5000, true), "what is held let go first");
	how = run("100", 4, 0, 0, 2, &end);
	CHECK(how == PORT_QUIT && end == 'S', "low, Close Port (%d %c)", how, end);
	/* frozen with its screen off (power pressed, no panel), then empty */
	how = run("100", 0, 14, 5, -1, &end);
	CHECK(how == PORT_BATTERY && end == 'S' && light == 1, "empty while frozen: woken, saved, power off (%d %c)", how, end);
	how = run("100", 5, 12, 0, 0, &end);
	CHECK(how == PORT_BATTERY && end == 'S' && asked == 1, "low, gone on with, then empty (%d %c %d)", how, end, asked);
	/* the popup */
	CHECK(plat_osd_port_words(), "words ready");
	say_at = 3;
	how = run("40", 0, 0, 0, 0, &end);
	CHECK(how == PORT_ENDED && notes == 1 && !note_up && note_px == ('M' << 8 | 'n') && note_polls >= 18 && note_polls <= 45,
	      "mute said over the port, and gone by itself (%d, up %d, %x, %d polls)", notes, note_up, note_px, note_polls);
	/* the line up as it is said, and raised again over it: never both */
	notes = bars = 0; vol_at = 2;
	how = run("40", 0, 0, 0, 0, &end);
	CHECK(notes == 1 && bars == 1 && !both && !note_up, "the line makes way for a popup (%d %d %d)", notes, bars, both);
	notes = bars = 0; vol_at = 6;
	how = run("40", 0, 0, 0, 0, &end);
	CHECK(notes == 1 && bars == 1 && !both && !note_up && !bar_up, "and a popup for the line (%d %d %d)", notes, bars, both);
	vol_at = 0;
	notes = 0;
	how = run("100", 5, 0, 0, 1, &end);
	CHECK(notes == 1 && !note_at_ask && !note_up, "gone before a panel (%d %d %d)", notes, note_at_ask, note_up);
	note_ok = 0; notes = 0;
	CHECK(!plat_osd_port_words(), "none where the device can't");
	how = run("20", 0, 0, 0, 0, &end);
	say_at = 0;
	note_ok = 1;
	(void)plat_osd_port_words();
	how = run("10", 0, 0, 0, 0, &end);
	CHECK(notes == 0, "and not said late in the next one (%d)", notes);
	{
		bool off;

		run_game("8", 0, &end, &off);
		CHECK(end == 'D' && !off, "a game, a good battery: it ends by itself, no power off (%c %d)", end, off);
		run_game("100", 5, &end, &off);
		CHECK(end == 'S' && off, "a game at empty: asked to end, it saves, then power off (%c %d)", end, off);
	}
	/* The clock floor while frozen (2026-12-18): a port's raised floor
	 * (1608 or 1800 MHz) stayed while it was frozen, its screen off, for as
	 * long as it was left. It rests at every freeze and comes back at every
	 * going on; an end puts the clock back by itself. */
	plat_port_rest_hook = rest;
	press2_at = 0;
	how = run("15", 4, 0, 0, 0, &end);
	CHECK(how == PORT_ENDED && end == 'D' && !strcmp(rests, "RG"), "low, gone on with: rests then goes on (%s)", rests);
	press2_at = 12;
	how = run("40", 0, 0, 5, -1, &end);
	CHECK(how == PORT_ENDED && end == 'D' && !strcmp(rests, "RG"),
	      "frozen with its screen off, then woken: rests then goes on (%d %c %s)", how, end, rests);
	press2_at = 0;
	how = run("100", 0, 0, 5, 1, &end);
	CHECK(how == PORT_POWER && end == 'S' && !strcmp(rests, "R"), "frozen, then Power Off: rests, no going on (%s)", rests);
	how = run("100", 0, 14, 5, -1, &end);
	CHECK(how == PORT_BATTERY && !strcmp(rests, "R"), "frozen, then empty: rests, no going on (%s)", rests);
	how = run("8", 0, 0, 0, 0, &end);
	CHECK(how == PORT_ENDED && !rests[0], "never frozen: never rests (%s)", rests);
	plat_port_rest_hook = NULL;

	vol_at = 2; bars = 0;
	how = run("40", 0, 0, 0, 0, &end);
	CHECK(how == PORT_ENDED && end == 'D' && bars == 1 && !bar_up && bar_polls >= 5 && bar_polls <= 25,
	      "the volume line: up once, gone by itself, the port not touched (%d %c, %d, up %d, %d looks)", how, end, bars, bar_up, bar_polls);
	bars = 0; bar_at_ask = 1;
	how = run("100", 0, 0, 4, 1, &end);
	CHECK(how == PORT_POWER && bars == 1 && !bar_at_ask && !bar_up, "gone before the power menu (%d, %d, %d)", bars, bar_at_ask, bar_up);
	bars = 0;
	how = run("100", 0, 4, 0, 0, &end);
	CHECK(how == PORT_BATTERY && end == 'S' && bars == 1 && !bar_up, "and at an empty battery (%d, %d)", bars, bar_up);
	bars = 0;
	how = run("4", 0, 0, 0, 0, &end);
	CHECK(how == PORT_ENDED && bars == 1 && !bar_up, "and when the port ends under it (%d, %d)", bars, bar_up);
	vol_at = 0;

	/* MENU + X in a port (2026-12-24): one picture, the light blinked and
	 * back on, and the port goes on to its own end; with nothing to read,
	 * no blink, which would say there was one */
	plat_shot_hook = on_shot;
	shot_at = 3; lit_off = 0;
	note_ok = 0;                     /* no popups: the light says it */
	(void)plat_osd_port_words();
	how = run("8", 0, 0, 0, 0, &end);
	CHECK(how == PORT_ENDED && end == 'D' && shots == 1 && lit_off == 1 && light == 1 && !asked,
	      "a screenshot: one, a blink, and the port goes on (%d %c, %d, light %d)", how, end, shots, light);
	no_fb = 1; lit_off = 0;
	how = run("8", 0, 0, 0, 0, &end);
	CHECK(how == PORT_ENDED && end == 'D' && shots == 1 && lit_off == 0, "one that can't be read: nothing said (%d, %d)", shots, lit_off);
	no_fb = 0; busy = 1; lit_off = 0;
	how = run("8", 0, 0, 0, 0, &end);
	CHECK(how == PORT_ENDED && end == 'D' && shots == 1 && lit_off == 0, "one while the last is written: no blink (%d, %d)", shots, lit_off);
	shot_at = 0; plat_shot_hook = NULL;

	plat_port_volume_hook = on_volume;
	mute_at = 3;
	how = run("8", 0, 0, 0, 0, &end);
	CHECK(how == PORT_ENDED && end == 'D' && mute_own == 1 && told == 1,
	      "mute in a port: applied, and told to a headset (own %d, told %d)", mute_own, told);
	mute_at = 0; plat_port_volume_hook = NULL;

	unlink(out);
	if (!fails) printf("ok: a port is warned of a low battery once, and ended cleanly at empty; a game run outright too\n");
	return fails != 0;
}
