/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The portable half of the platform layer: what every device shares. The
 * settings the library database holds for games, the input helpers, running
 * and spawning children, the power-off request and the volume and brightness
 * line. The device itself is in src/device/<name>.c, chosen at build time,
 * and the Diatom transport is in resident.c. */
#include "crtfilter.h"
#include "db.h"
#include "device.h"
#include "notice.h"
#include "platform.h"

#include "ui.h"   /* the settings line shares the rail's weight and palette */

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/resource.h>
#include <sys/types.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <time.h>
#include <unistd.h>
#ifdef __linux__
#include <sys/ioctl.h>
#include <linux/rtc.h>
#endif

/* Hold-to-repeat. Short delay and a quick rate: this is a shelf you sweep
 * along, and waiting on a key repeat is the most obvious kind of slow. */
#define REPEAT_DELAY_MS 300
#define REPEAT_RATE_MS  90

/* ---- core options, read once from the library database ------------------- */
/* Lines before any [SECTION] apply to every game; a [TAG] section applies only
 * to that system, keyed on the same tag systems.cfg uses for saves and states.
 *
 * The per-system half exists because mgba_gb_model cannot be set globally.
 * Autodetect is right for Game Boy Color and GBA and wrong only for Game Boy,
 * where it reads the SGB flag and boots a Super Game Boy - a SNES accessory -
 * so a DMG cartridge comes out colorized and framed in a border, on a shelf
 * that says Game Boy. Pinning the model globally would force GBC titles into
 * DMG mode too, and a 0xC0 cartridge would refuse to boot. */
#define COREOPT_MAX 48
static struct { char tag[8]; char kv[192]; } coreopts[COREOPT_MAX];
static int  ncoreopts = -1;   /* -1 = not read yet */

static bool coreopt_row(const char *key, const char *value, void *ctx)
{
	const char *rest = key + strlen("coreopt.");
	const char *dot = strchr(rest, '.');
	char kv[192];

	(void)ctx;
	if (!dot || ncoreopts >= COREOPT_MAX) return ncoreopts < COREOPT_MAX;

	/* Refused, not stored short. Half a key=value pair is still a
	 * valid-looking one, and it would be sent to a core as though someone
	 * meant it. */
	if ((size_t)(dot - rest) >= sizeof coreopts[0].tag ||
	    snprintf(kv, sizeof kv, "%s=%s", dot + 1, value) >= (int)sizeof kv) {
		fprintf(stderr, "coreopts: entry too long, ignoring: %.40s\n", key);
		return true;
	}
	snprintf(coreopts[ncoreopts].tag, sizeof coreopts[0].tag, "%.*s",
	         (int)(dot - rest), rest);
	snprintf(coreopts[ncoreopts].kv, sizeof coreopts[0].kv, "%s", kv);
	ncoreopts++;
	return true;
}

/* Keys are "coreopt.<tag>.<option>", with an empty tag for a global - so
 * "coreopt..mgba_sgb_borders" is global and "coreopt.GB.mgba_gb_model" is not.
 * The empty segment looks odd and is the point: one prefix scan brings back
 * both kinds, and coreopt_nth below still decides precedence. */
static void coreopts_load(void)
{
	ncoreopts = 0;
	db_each_prefix(db_lib(), "coreopt.", coreopt_row, NULL);
}

/* Global entries first, then this tag's, so a system can override a global. */
static int coreopt_nth(const char *tag, int want, const char **out)
{
	int pass, i, seen = 0;
	for (pass = 0; pass < 2; pass++)
		for (i = 0; i < ncoreopts; i++) {
			bool global = coreopts[i].tag[0] == '\0';
			if (pass == 0 ? !global : global) continue;
			if (pass == 1 && (!tag || strcmp(coreopts[i].tag, tag))) continue;
			if (seen++ == want) { if (out) *out = coreopts[i].kv; return 1; }
		}
	return 0;
}

/* ChaOS: read them again, after a setting that is one changed (Crop Overscan) */
void plat_coreopt_reload(void)
{
	ncoreopts = -1;
}

int plat_coreopt_count(const char *tag)
{
	int n = 0;
	if (ncoreopts < 0) coreopts_load();
	while (coreopt_nth(tag, n, NULL)) n++;
	return n;
}

const char *plat_coreopt(const char *tag, int i)
{
	const char *kv = "";
	if (ncoreopts < 0) coreopts_load();
	coreopt_nth(tag, i, &kv);
	return kv;
}

/* ChaOS: this game's own options (gamecore.h), set by the launcher before
 * each launch and sent after the folder's, so they win */
static char g_game_kv[8][64];
static int  g_game_n;

void plat_coreopt_game(const char kv[][64], int n)
{
	int i;

	g_game_n = n < 8 ? n : 8;
	for (i = 0; i < g_game_n; i++) snprintf(g_game_kv[i], sizeof g_game_kv[i], "%s", kv[i]);
}

int plat_coreopt_game_count(void) { return g_game_n; }
const char *plat_coreopt_game_at(int i) { return i >= 0 && i < g_game_n ? g_game_kv[i] : ""; }

/* ---- turbo, read once from the library database -------------------------- */
/* One canonical map per system tag, handed to Diatom after RUN. Diatom makes a
 * pulse a property of a BINDING, so `x:a~3,y:b~3` is the whole feature: X
 * becomes a turbo A and Y a turbo B, three frames pressed and three released.
 *
 * Per system because it is only safe where those two buttons are SPARE. Seven of
 * the eleven consoles here have two face buttons; a Genesis 6-button pad and a
 * SNES pad use X and Y for real, and turbo would take them away.
 *
 * A file rather than a table in the binary because the rate is exactly the sort
 * of thing a player wants to change, and because a remap screen would one day
 * write this same field over the same protocol. */
#define TURBO_MAX 16
static struct { char tag[8]; char map[96]; } turbos[TURBO_MAX];
static int nturbos = -1;                     /* -1 = not read yet */

static bool turbo_row(const char *key, const char *value, void *ctx)
{
	const char *tag = key + strlen("turbo.");

	(void)ctx;
	if (nturbos >= TURBO_MAX) return false;
	/* Refused, not stored short. Half a map is a map nobody wrote, and Diatom
	 * rejects a bad one whole - after the game is already up, where the
	 * refusal is invisible. */
	if (strlen(tag) >= sizeof turbos[0].tag ||
	    strlen(value) >= sizeof turbos[0].map) {
		fprintf(stderr, "turbo: entry too long, ignoring: %.32s\n", tag);
		return true;
	}
	snprintf(turbos[nturbos].tag, sizeof turbos[0].tag, "%s", tag);
	snprintf(turbos[nturbos].map, sizeof turbos[0].map, "%s", value);
	nturbos++;
	return true;
}

static void turbos_load(void)
{
	nturbos = 0;
	db_each_prefix(db_lib(), "turbo.", turbo_row, NULL);
}

/* The map for this system, or NULL for one that wants none. */
const char *plat_turbo_map(const char *tag)
{
	int i;

	if (nturbos < 0) turbos_load();
	if (!tag) return NULL;
	for (i = 0; i < nturbos; i++)
		if (!strcmp(turbos[i].tag, tag)) return turbos[i].map;
	return NULL;
}

void paths_init(void)
{
	const char *v;
	if ((v = getenv("TORTOS_ROOT"))) P_ROOT = v;
	if ((v = getenv("TORTOS_CARD"))) P_CARD = v;
	if ((v = getenv("TORTOS_ROMS"))) P_ROMS = v;
	if ((v = getenv("TORTOS_USERDATA"))) P_USERDATA = v;
	if ((v = getenv("TORTOS_SHARED"))) P_SHARED = v;
	if ((v = getenv("TORTOS_WEB")))    P_WEB = v;
	if ((v = getenv("TORTOS_FONT"))) P_FONT = v;
}

unsigned plat_now_ms(void) { return SDL_GetTicks(); }

void plat_set_btn(in_state *st, in_button b, bool down)
{
	if (b == IN_NONE) return;
	if (down && !st->down[b]) {
		st->pressed[b] = true;
		st->down_since[b] = SDL_GetTicks();
		st->last_repeat[b] = 0;
	}
	st->down[b] = down;
}

/* Set from main's SIGTERM handler. Surfaced here rather than checked at each
 * call site because `quit_requested` is already polled by every loop in the
 * program, so one assignment reaches all of them - including modal loops that
 * were written later and would otherwise have to remember. The keyboard was
 * exactly that case: it checked quit_requested and not main's want_quit, so
 * SIGTERM was ignored while it was open, and a restart from the shell did
 * nothing until the process was killed with -9. */
static volatile sig_atomic_t g_terminating;

void plat_terminate(void) { g_terminating = 1; }
bool plat_terminating(void) { return g_terminating != 0; }

bool in_repeat(in_state *st, in_button b)
{
	if (st->pressed[b]) return true;
	if (!st->down[b]) return false;
	Uint32 now = SDL_GetTicks();
	if (now - st->down_since[b] < REPEAT_DELAY_MS) return false;
	if (now - st->last_repeat[b] < REPEAT_RATE_MS) return false;
	st->last_repeat[b] = now;
	return true;
}

/* Whether the last game ended because the player hit power rather than because
 * they quit. The launcher owns the shutdown sequence, so it has to be able to
 * tell the two apart when control comes back. */
static bool run_power_pressed;

bool plat_run_power_pressed(void) { return run_power_pressed; }
void plat_note_power_pressed(void) { run_power_pressed = true; }
void plat_set_power_pressed(bool on) { run_power_pressed = on; }

extern char **environ;

/* The environment a child starts with: this process's, with `envkv` laid over
 * it - each "KEY=VALUE" replacing any KEY already there. Built BEFORE the fork
 * and handed to execve, so between fork and exec the child calls nothing but
 * chdir, setsid, execve, write and _exit.
 *
 * Both forks below used to putenv each pair in the child, and one reported a
 * failed exec with fprintf. Neither is async-signal-safe, which is all POSIX
 * promises a child of a threaded process may call before it execs - and this
 * process has threads, the art resizer among them writing to stderr. Whether
 * glibc's own fork makes those two safe anyway was never checked; building the
 * environment first removes the question.
 *
 * The strings are borrowed, not copied: environ's and the caller's both outlive
 * the exec that uses them. Only the array is allocated, and the parent frees it
 * once the fork is done. */
static char **child_environ(const char *const envkv[])
{
	size_t have = 0, add = 0, i, k, n = 0;
	char **out;

	while (environ && environ[have]) have++;
	while (envkv && envkv[add]) add++;
	if (!(out = malloc((have + add + 1) * sizeof *out))) return NULL;
	for (i = 0; i < have; i++) {
		const char *eq = strchr(environ[i], '=');
		size_t klen = eq ? (size_t)(eq - environ[i]) : strlen(environ[i]);
		bool replaced = false;

		for (k = 0; k < add && !replaced; k++)
			replaced = !strncmp(envkv[k], environ[i], klen) && envkv[k][klen] == '=';
		if (!replaced) out[n++] = environ[i];
	}
	for (k = 0; k < add; k++)
		if (strchr(envkv[k], '=')) out[n++] = (char *)envkv[k];
	out[n] = NULL;
	return out;
}

int plat_run(char *const argv[], const char *const envkv[], const char *workdir)
{
	pid_t pid;
	char **env = child_environ(envkv);
	size_t alen = strlen(argv[0]);

	if (!env) return -1;
	run_power_pressed = false;
	pid = fork();
	if (pid < 0) { free(env); return -1; }
	if (pid == 0) {
		ssize_t w;

		if (workdir) {
			if (chdir(workdir) != 0) { /* still try to run */ }
		}
		execve(argv[0], argv, env);
		/* write, not fprintf - see child_environ. */
		w = write(2, "execve ", 7);
		w = write(2, argv[0], alen);
		w = write(2, ": failed\n", 9);
		(void)w;
		_exit(127);
	}
	free(env);
	int status = 0;
#ifdef __linux__
	/* Escape hatch: a core that dead-ends (a bad ROM, a missing BIOS) leaves
	 * the child showing an error screen that eats no input. Watch the power
	 * button while waiting and end the child on a press. */
	device_power_pressed();          /* drain stale events */
	int ms_since_term = -1;
	for (;;) {
		pid_t r = waitpid(pid, &status, WNOHANG);
		if (r == pid) break;
		if (r < 0) return -1;
		usleep(100 * 1000);
		if (device_power_pressed() && ms_since_term < 0) {
			run_power_pressed = true;
			kill(pid, SIGTERM);
			ms_since_term = 0;
		}
		/* ChaOS: the battery, as plat_run_port watches it: at empty the
		 * game is asked to end as the power button asks (Diatom saves on
		 * TERM), and the caller powers off (plat_run_power_pressed). This
		 * path, the emulator run outright when the resident one can't be,
		 * had no watch: the power chip cut the Brick off mid-game (the
		 * review, 2026-12-08; check-portbatt). No low warning: nothing of
		 * the launcher's can be drawn over it. */
		if (ms_since_term < 0 && plat_port_battery_hook &&
		    plat_port_battery_hook() == PORT_BATT_EMPTY) {
			fprintf(stderr, "battery: empty, ending the game and powering off\n");
			run_power_pressed = true;
			kill(pid, SIGTERM);
			ms_since_term = 0;
		}
		if (ms_since_term >= 0) {
			ms_since_term += 100;
			if (ms_since_term > 3000) {
				kill(pid, SIGKILL);
				ms_since_term = -1;
			}
		}
	}
#else
	if (waitpid(pid, &status, 0) < 0) return -1;
#endif
	return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

/* ChaOS: a port. Unlike a game, nothing on the other end is listening for a
 * quit - a port is a script that starts its own programs (the game, gptokeyb,
 * a runtime it mounts) - so the launcher keeps a hand on it: its own process
 * group, ended as a group. The pad is only read here, never grabbed; the port
 * reads the same buttons itself. */
/* ChaOS: power held this long during a port powers off (a press pauses) */
#define PORT_POWER_HOLD_MS 3000

/* ChaOS: what the kernel counted for the last port, when it was reaped
 * (Logging > Performance); zeroed when one starts */
static struct rusage g_port_ru;
static unsigned      g_port_ms;

static void port_group_end(pid_t pid, int *status)
{
	int waited;

	kill(-pid, SIGTERM);
	for (waited = 0; waited < 3000; waited += 100) {
		pid_t r = waitpid(pid, status, WNOHANG);

		if (r == pid || r < 0) break;
		usleep(100 * 1000);
	}
	kill(-pid, SIGKILL);
	waitpid(pid, status, 0);
}

int plat_group_start(char *const argv[], const char *const envkv[])
{
	pid_t pid;
	char **env = child_environ(envkv);
	size_t alen = strlen(argv[0]);

	if (!env) return -1;
	memset(&g_port_ru, 0, sizeof g_port_ru);
	g_port_ms = plat_now_ms();
	pid = fork();
	if (pid == 0) {
		ssize_t w;

		setpgid(0, 0);
		execve(argv[0], argv, env);
		w = write(2, "execve ", 7);
		w = write(2, argv[0], alen);
		w = write(2, ": failed\n", 9);
		(void)w;
		_exit(127);
	}
	free(env);
	if (pid > 0) setpgid(pid, pid);
	return (int)pid;
}

bool plat_group_runs(int pid)
{
	siginfo_t si;

	/* looked at, not reaped: plat_group_finish wants its exit code */
	memset(&si, 0, sizeof si);
	return pid > 0 && waitid(P_PID, (id_t)pid, &si, WEXITED | WNOHANG | WNOWAIT) == 0 && si.si_pid == 0;
}

int plat_group_finish(int pid, unsigned grace_ms)
{
	unsigned t0 = plat_now_ms();
	int status = 0;

	if (pid <= 0) return -1;
	while (plat_group_runs(pid) && plat_now_ms() - t0 < grace_ms) usleep(20 * 1000);
	if (plat_group_runs(pid)) {
		kill(-pid, SIGTERM);
		for (t0 = plat_now_ms(); plat_group_runs(pid) && plat_now_ms() - t0 < 3000; ) usleep(50 * 1000);
	}
	kill(-pid, SIGKILL);   /* and whatever it left running */
	if (wait4(pid, &status, 0, &g_port_ru) < 0) return -1;
	g_port_ms = plat_now_ms() - g_port_ms;
	return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

void plat_child_input(in_state *st) { device_child_poll(st); }
void plat_child_grab(bool on) { device_child_grab(on); }
bool plat_power_event(bool *down) { return device_power_event(down); }
bool plat_child_held(void) { return device_child_held(); }

bool plat_port_usage(long *maxrss_kb, int *cpu_pct, unsigned *secs)
{
	unsigned long long us = (unsigned long long)g_port_ru.ru_utime.tv_sec * 1000000ull + g_port_ru.ru_utime.tv_usec +
	                        (unsigned long long)g_port_ru.ru_stime.tv_sec * 1000000ull + g_port_ru.ru_stime.tv_usec;

	if (!g_port_ms || !g_port_ru.ru_maxrss) return false;
	*maxrss_kb = g_port_ru.ru_maxrss;
	*cpu_pct = (int)(us / 10ull / g_port_ms);   /* us*100 / (ms*1000) */
	*secs = g_port_ms / 1000;
	return true;
}

/* ChaOS: popups can be shown over a port (plat_osd_port_words) */
static bool port_notes;

void (*plat_port_volume_hook)(void);
int (*plat_port_battery_hook)(void);
bool plat_port_battery_asks;
bool plat_port_home_asks;
void (*plat_port_rest_hook)(bool rest);
#define PORT_REST(on) do { if (plat_port_rest_hook) plat_port_rest_hook(on); } while (0)

int plat_run_port(char *const argv[], const char *const envkv[], const char *workdir,
                  int *how, int (*on_power)(void *ctx), void *ctx)
{
	pid_t pid;
	char **env = child_environ(envkv);
	size_t alen = strlen(argv[0]);
	int status = 0;

	*how = PORT_ENDED;
	if (!env) return -1;
	run_power_pressed = false;
	memset(&g_port_ru, 0, sizeof g_port_ru);
	g_port_ms = plat_now_ms();
	pid = fork();
	if (pid < 0) { free(env); return -1; }
	if (pid == 0) {
		ssize_t w;

		setpgid(0, 0);
		if (workdir) {
			if (chdir(workdir) != 0) { /* still try to run */ }
		}
		execve(argv[0], argv, env);
		w = write(2, "execve ", 7);
		w = write(2, argv[0], alen);
		w = write(2, ": failed\n", 9);
		(void)w;
		_exit(127);
	}
	free(env);
	setpgid(pid, pid);   /* the same, from this side: whichever runs first */
#ifdef __linux__
	{
		in_state in;
		Uint32 power_since = 0;
		bool paused = false, power_down = false, warned = false;

		memset(&in, 0, sizeof in);
		device_power_pressed();
		device_power_event(NULL);
		for (;;) {
			pid_t r = wait4(pid, &status, WNOHANG, &g_port_ru);
			bool press, home;
			int batt;

			if (r == pid) break;
			if (r < 0) { plat_osd_port_end(); return -1; }
			usleep(50 * 1000);
			device_child_poll(&in);
			/* ChaOS: the slider's mute: the level is this side's here, a
			 * headset's too. Without it mute did nothing in a port, and one
			 * muted before stayed so (the separate review, 2026-12-25) */
			if (plat_mute_poll(true) && plat_port_volume_hook) plat_port_volume_hook();
			/* Before anything else, frozen with its screen off too: the
			 * battery runs down all the same */
			batt = plat_port_battery_hook ? plat_port_battery_hook() : PORT_BATT_OK;
			if (batt == PORT_BATT_EMPTY) {
				fprintf(stderr, "battery: empty, ending the port and powering off\n");
				*how = PORT_BATTERY;
				kill(-pid, SIGCONT);
				plat_backlight(true);
				plat_osd_port_end();
				port_group_end(pid, &status);
				break;
			}
			/* ChaOS: power never ends a port outright - a port keeps its
			 * own saves, and a slip of the thumb would lose everything
			 * since the last one. A press freezes the whole port where it
			 * is (SIGSTOP to its group) and asks: Resume or Power Off
			 * (on_power, the launcher's popup). Where it can't ask, the
			 * screen goes off instead and the next press brings the port
			 * back; held for PORT_POWER_HOLD_MS, power powers off. */
			press = device_power_event(&power_down);
			home = !press && !paused && plat_port_home_asks && in.pressed[IN_HOME];
			press = press || home;
			if (power_down) {
				if (!power_since) power_since = ms_mark(SDL_GetTicks());
			} else {
				power_since = 0;
			}
			if (paused && power_since && SDL_GetTicks() - power_since >= PORT_POWER_HOLD_MS) {
				*how = PORT_POWER;
				kill(-pid, SIGCONT);
				plat_backlight(true);
				plat_osd_port_end();
				port_group_end(pid, &status);
				break;
			}
			if (press && paused) {
				paused = false;
				plat_backlight(true);
				PORT_REST(false);
				kill(-pid, SIGCONT);
				memset(&in, 0, sizeof in);
				continue;
			}
			if (press || (batt == PORT_BATT_LOW && !warned && !paused)) {
				int said;

				warned = warned || batt == PORT_BATT_LOW;
				plat_osd_port_end();         /* the popup draws its own */
				kill(-pid, SIGSTOP);
				PORT_REST(true);
				plat_port_battery_asks = !press;
				said = on_power ? on_power(ctx) : -1;
				plat_port_battery_asks = false;
				if ((!press || home) && said < 0) said = 0;   /* nobody pressed, or Home did and it couldn't ask: it goes on */
				device_power_event(&power_down);    /* the presses that answered it */
				power_since = 0;
				memset(&in, 0, sizeof in);
				if (said >= 1 && said <= 3) {
					*how = said == 1 ? PORT_POWER : said == 2 ? PORT_QUIT : PORT_BATTERY;
					kill(-pid, SIGCONT);
					plat_osd_port_end();
					port_group_end(pid, &status);
					break;
				}
				if (said == 0) { PORT_REST(false); kill(-pid, SIGCONT); continue; }
				paused = true;
				plat_backlight(false);
				continue;
			}
			if (paused) continue;   /* nothing else while it sleeps */
			{
				bool up = in_repeat(&in, IN_VOLUP), dn = in_repeat(&in, IN_VOLDN);

				if (up) plat_volume_nudge(+1);
				if (dn) plat_volume_nudge(-1);
				/* ChaOS: and to the headset, when the port's sound is there */
				if ((up || dn) && plat_port_volume_hook) plat_port_volume_hook();
			}
			/* ChaOS: MENU and the volume keys, brightness, in ports too */
			if (in_repeat(&in, IN_BRIGHTUP)) plat_brightness_nudge(+1);
			if (in_repeat(&in, IN_BRIGHTDN)) plat_brightness_nudge(-1);
			plat_osd_port();
			plat_port_opaque_keep(pid);
			/* ChaOS: MENU + X, a screenshot. The port held still for the copy,
			 * a few hundredths of a second, so the page on show isn't drawn on
			 * meanwhile; its popup says when it is kept, and where none can
			 * be shown the light blinks once, a camera's. */
			if (plat_shot_take() && plat_shot_hook) {
				SDL_Surface *s;

				kill(-pid, SIGSTOP);
				usleep(4 * 1000);
				s = device_fb_frame();
				kill(-pid, SIGCONT);
				if (s && plat_shot_hook(s) && !port_notes) {
					plat_backlight(false);
					usleep(60 * 1000);
					plat_backlight(true);
				}
			}
			/* Select+Start: out to ChaOS, at once */
			if (in.down[IN_SELECT] && in.down[IN_START]) {
				*how = PORT_QUIT;
				plat_osd_port_end();
				port_group_end(pid, &status);
				break;
			}
		}
		plat_osd_port_end();
		/* Whatever the script left running behind it */
		kill(-pid, SIGKILL);
	}
#else
	if (wait4(pid, &status, 0, &g_port_ru) < 0) return -1;
#endif
	g_port_ms = plat_now_ms() - g_port_ms;
	return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

/* Start a child that outlives this process. Double-forked, so the middle
 * child is reaped here and the grandchild is inherited by init rather than
 * becoming a zombie nobody waits for. */
bool plat_spawn_detached(char *const argv[], const char *const envkv[],
                         const char *workdir)
{
	char **env = child_environ(envkv);
	struct rlimit rl;
	int top = 1024, fd;
	pid_t pid;

	/* EVERYTHING ABOVE STDERR IS CLOSED IN THE CHILD, before it becomes the
	 * program asked for.
	 *
	 * Fork hands a child every descriptor this process has open: the resident
	 * emulator's socket, Muse's, the display, the GPU, four input devices,
	 * the font. A short-lived child drops them when it exits. A DAEMON keeps
	 * them for as long as it lives, and Muse is meant to outlive the launcher.
	 * That froze the Brick on 2026-09-18: Muse held a dead launcher's end of
	 * Diatom's socket, so Diatom never saw it close, and the restarted
	 * launcher blocked in connect before its first frame. Diatom's half is
	 * that the newest connection wins; this is ours.
	 *
	 * By number up to the limit, not by listing /proc/self/fd: listing
	 * allocates, and after fork in a threaded process only async-signal-safe
	 * calls are safe - close is one. The limit is read here, before fork, for
	 * the same reason. 1024 on the Brick, with about thirty open. stdout and
	 * stderr stay: they are the log, and a daemon's lines belong in it. */
	if (getrlimit(RLIMIT_NOFILE, &rl) == 0 && rl.rlim_cur != RLIM_INFINITY)
		top = rl.rlim_cur < 65536 ? (int)rl.rlim_cur : 65536;

	if (!env) return false;
	pid = fork();
	if (pid < 0) { free(env); return false; }
	if (pid == 0) {
		if (fork() == 0) {
			setsid();
			for (fd = 3; fd < top; fd++) close(fd);
			if (workdir) { if (chdir(workdir) != 0) { /* still try */ } }
			execve(argv[0], argv, env);
			_exit(127);
		}
		_exit(0);
	}
	free(env);
	waitpid(pid, NULL, 0);
	return true;
}

bool plat_frozen;
void plat_present_freeze(void) { plat_frozen = true; }

void plat_request_poweroff(void)
{
	FILE *f = fopen(TORTOS_POWEROFF_FLAG, "w");
	if (f) fclose(f);
}

/* The settings indicator: a thin line across the very top on any volume or
 * brightness change, tinted by which of the two it is -- warm for brightness,
 * cyan for volume. Diatom draws its own thin bar in game for the same reason,
 * so the feedback is one thing everywhere instead of a launcher line here and
 * another firmware's pill there; the tint is the part Diatom has to be taught
 * to match. Still no glyph and no number: the color and the button you just
 * pressed agree, and neither needs a label. */
#define OSD_LINE_H     UI_BAR_H
#define OSD_PAD        3    /* half-black scrim above and below */
#define OSD_WINDOW_MS  900  /* visible this long after the last change */

static int    osd_kind = 0; /* 0 none, 1 brightness, 2 volume */
static int    osd_val = 0, osd_max = 1;
static Uint32 osd_shown_at = 0;

/* ChaOS: words waiting to be shown (plat_osd_say, from any thread) */
static void  *osd_said;                     /* a const char *, by SDL_Atomic* */
static const char *osd_words;
static Uint32 osd_words_at;
static SDL_Texture  *osd_note;              /* them, drawn as a game's popup is */
static SDL_Renderer *osd_note_r;
#define OSD_WORDS_MS 1300

void plat_osd_say(const char *words) { SDL_AtomicSetPtr(&osd_said, (void *)(uintptr_t)words); }

/* The renderer is going, and its textures with it */
void plat_osd_forget(void) { osd_note = NULL; osd_words = NULL; }

/* The very popup a game shows (notice.c), where Diatom puts it: it was a flat
 * black box of its own (the maintainer, 2026-12-26) */
static void osd_draw_words(SDL_Renderer *r)
{
	const char *w = SDL_AtomicSetPtr(&osd_said, NULL), *nl;
	char head[64];
	int tw, th;

	if (osd_note && osd_note_r != r) osd_note = NULL;   /* went with the other one */
	if (w) {
		osd_words = w;
		osd_words_at = SDL_GetTicks();
		if (osd_note) SDL_DestroyTexture(osd_note);
		nl = strchr(w, '\n');
		snprintf(head, sizeof head, "%.*s", nl ? (int)(nl - w) : 0, w);
		osd_note = notice_texture(r, head, nl ? nl + 1 : w);
		osd_note_r = r;
	}
	if (osd_words && (!osd_note || SDL_GetTicks() - osd_words_at > OSD_WORDS_MS)) osd_words = NULL;
	if (!osd_words) {
		if (osd_note) SDL_DestroyTexture(osd_note);
		osd_note = NULL;
		return;
	}
	SDL_QueryTexture(osd_note, NULL, NULL, &tw, &th);
	SDL_RenderCopy(r, osd_note, NULL, &(SDL_Rect){ (TORTOS_SCREEN_W - tw) / 2,
	               TORTOS_SCREEN_H - th - TORTOS_SCREEN_H / 24, tw, th });
}

/* ---- ChaOS: MENU + X, a screenshot (platform.h) ---- */
bool (*plat_shot_hook)(SDL_Surface *s);
void (*plat_over_hook)(SDL_Renderer *r);
const uint32_t *(*plat_over_soft)(int *lines);
static bool   shot_asked;
static Uint32 shot_asked_at;

void plat_shot_press(in_state *st)
{
	shot_asked = true;
	shot_asked_at = SDL_GetTicks();
	osd_words = NULL;            /* the last one's "saved" isn't in this one */
	/* Most screens draw only when something changes, and at least once a
	 * second. MENU as held, with no press, is something they redraw for and
	 * nothing acts on: the device lets go of it on the next poll. */
	st->down[IN_MENU] = true;
}

bool plat_shot_take(void)
{
	bool yes = shot_asked && SDL_GetTicks() - shot_asked_at < 2000;

	/* older: pressed where nothing was drawn (Muse locked): not a frame
	 * of whatever comes after */
	shot_asked = false;
	return yes;
}

void plat_shot_frame(SDL_Renderer *r, const uint32_t *over, int lines)
{
	SDL_Surface *s;
	int w = 0, h = 0;

	if (!shot_asked || SDL_GetRenderTarget(r)) return;
	if (!plat_shot_take() || !plat_shot_hook) return;
	if (SDL_GetRendererOutputSize(r, &w, &h) != 0 || w <= 0 || h <= 0 ||
	    !(s = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_XRGB8888))) return;
	if (SDL_RenderReadPixels(r, NULL, SDL_PIXELFORMAT_XRGB8888, s->pixels, s->pitch) != 0) {
		fprintf(stderr, "screenshot: the frame couldn't be read: %s\n", SDL_GetError());
		SDL_FreeSurface(s);
		return;
	}
	if (over) {
		int y;

		for (y = 0; y < h; y++) {
			uint32_t *p = (uint32_t *)((uint8_t *)s->pixels + (size_t)y * s->pitch);

			crt_through(p, p, over + (size_t)(y % lines) * w, w);
		}
	}
	/* (a PNG with no clearness in it) */
	{
		SDL_Surface *c = SDL_ConvertSurfaceFormat(s, SDL_PIXELFORMAT_RGB24, 0);

		SDL_FreeSurface(s);
		if (!(s = c)) return;
	}
	plat_shot_hook(s);
}

void plat_osd_show(int kind, int val, int max)
{
	osd_kind = kind;
	osd_max = max > 0 ? max : 1;
	osd_val = val < 0 ? 0 : (val > osd_max ? osd_max : val);
	osd_shown_at = SDL_GetTicks();
}

/* One past the last tick plat_draw_osd still draws it on, since that test is
 * `>`: asking at exactly the window's end would still find it showing. */
Uint32 plat_osd_until(void)
{
	Uint32 bar = osd_kind ? osd_shown_at + OSD_WINDOW_MS + 1 : UINT32_MAX;
	Uint32 words = osd_words ? osd_words_at + OSD_WORDS_MS + 1 : UINT32_MAX;

	return bar < words ? bar : words;
}


/* ChaOS: the line over a port, PICO-8 and Dreamcast, which draw the screen
 * themselves: the display engine draws it (displayer.h). Asked at each look at
 * the keys; it does something only as the line comes, changes and goes. Mute
 * has no words there: an empty line, and the level's again after. */
static int  port_kind, port_val;
static bool port_muted, port_seen;

/* What may be said over a port, drawn as popups before it starts: the words
 * are compared, not the pointers */
static const char *const PORT_WORDS[] = { "Mute\nOn", "Mute\nOff", PLAT_MUTED_SAY, "Screenshot\nSaved", "Screenshot\nCouldn't save" };
#define PORT_NWORDS (int)(sizeof PORT_WORDS / sizeof PORT_WORDS[0])
static struct { unsigned char *px; int w, h; } port_note[PORT_NWORDS];
static Uint32 port_note_at;                 /* one is up, since; 0 for none */

bool plat_osd_port_words(void)
{
	int i;

	port_notes = device_note_ready();
	for (i = 0; port_notes && i < PORT_NWORDS; i++) {
		const char *nl = strchr(PORT_WORDS[i], '\n');
		char head[64];

		/* anew each time: the look may have changed */
		free(port_note[i].px);
		snprintf(head, sizeof head, "%.*s", (int)(nl - PORT_WORDS[i]), PORT_WORDS[i]);
		port_note[i].px = notice_pixels(head, nl + 1, &port_note[i].w, &port_note[i].h);
	}
	return port_notes;
}

/* The words waiting, shown; whether they are up. Where they can't be they are
 * let go of: said on the shelf afterwards, "Mute On" would be old news. */
static bool port_say(void)
{
	const char *w;
	int i;

	if (port_note_at && SDL_GetTicks() - port_note_at > OSD_WORDS_MS) {
		device_note(NULL, 0, 0);
		port_note_at = 0;
	}
	if (!(w = SDL_AtomicSetPtr(&osd_said, NULL)) || !port_notes) return false;
	for (i = 0; i < PORT_NWORDS && strcmp(w, PORT_WORDS[i]); i++) ;
	if (i == PORT_NWORDS || !port_note[i].px) return false;
	/* the volume line makes way: mute's first key raised it, and what the
	 * display engine shows between two layers of one channel isn't known */
	device_bar(0, 0, 0, 0, 0);
	osd_kind = port_kind = 0;
	if (!device_note(port_note[i].px, port_note[i].w, port_note[i].h)) {
		port_notes = false;        /* so a screenshot blinks from now on */
		return false;
	}
	port_note_at = SDL_GetTicks();
	if (!port_note_at) port_note_at = 1;
	return true;
}

void plat_osd_port(void)
{
	bool muted = plat_muted(), said = port_say();

	/* mute empties the volume line where no popup says it */
	if (port_seen && muted != port_muted && !said) plat_osd_show(2, muted ? 0 : plat_volume_get(), plat_volume_max());
	port_muted = muted;
	port_seen = true;
	if (osd_kind && SDL_GetTicks() - osd_shown_at > OSD_WINDOW_MS) osd_kind = 0;
	if (osd_kind == port_kind && (!osd_kind || osd_val == port_val)) return;
	port_kind = osd_kind;
	port_val = osd_val;
	if (osd_kind && port_note_at) {      /* and a popup for the line, as above */
		device_note(NULL, 0, 0);
		port_note_at = 0;
	}
	if (osd_kind) {
		SDL_Color c = osd_kind == 1 ? UI_OSD_BRIGHT : UI_OSD_VOLUME;

		device_bar(osd_val, osd_max, (unsigned)c.r << 16 | (unsigned)c.g << 8 | c.b, OSD_LINE_H, OSD_PAD);
	} else {
		device_bar(0, 0, 0, 0, 0);
	}
}

void plat_osd_port_end(void)
{
	device_bar(0, 0, 0, 0, 0);
	if (port_note_at) device_note(NULL, 0, 0);
	port_note_at = 0;
	port_kind = 0;
	port_seen = false;
}

void plat_draw_osd(SDL_Renderer *r)
{
	osd_draw_words(r);
	if (!osd_kind) return;
	if (SDL_GetTicks() - osd_shown_at > OSD_WINDOW_MS) { osd_kind = 0; return; }

	float pct = (float)osd_val / osd_max;
	if (pct < 0) pct = 0; else if (pct > 1) pct = 1;

	SDL_Color fill = osd_kind == 1 ? UI_OSD_BRIGHT : UI_OSD_VOLUME;
	int W = TORTOS_SCREEN_W;
	SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
	SDL_SetRenderDrawColor(r, 0, 0, 0, 128);                 /* scrim */
	SDL_RenderFillRect(r, &(SDL_Rect){ 0, 0, W, OSD_LINE_H + OSD_PAD * 2 });
	SDL_SetRenderDrawColor(r, 60, 62, 72, 255);              /* faint track */
	SDL_RenderFillRect(r, &(SDL_Rect){ 0, OSD_PAD, W, OSD_LINE_H });
	SDL_SetRenderDrawColor(r, fill.r, fill.g, fill.b, 255);
	SDL_RenderFillRect(r, &(SDL_Rect){ 0, OSD_PAD, (int)(W * pct), OSD_LINE_H });
}

/* ---- Date & Time ---------------------------------------------------------- */

bool plat_clock_set(time_t t)
{
	struct timeval tv = { .tv_sec = t, .tv_usec = 0 };

	if (settimeofday(&tv, NULL) != 0) {
		fprintf(stderr, "clock: settimeofday: %s\n", strerror(errno));
		return false;
	}
#ifdef __linux__
	/* The hardware clock keeps UTC, as the kernel reads it back at boot
	 * (CONFIG_RTC_HCTOSYS). Without this the time set here would last until
	 * the next power-off - on the Pixel 2, back to whatever the clock held
	 * before, 2018 on one never set. */
	{
		struct tm tm;
		struct rtc_time rt;
		int fd = open("/dev/rtc0", O_WRONLY | O_CLOEXEC);

		if (fd < 0) {
			fprintf(stderr, "clock: no hardware clock: %s\n", strerror(errno));
			return true;
		}
		gmtime_r(&t, &tm);
		memset(&rt, 0, sizeof rt);
		rt.tm_year = tm.tm_year; rt.tm_mon = tm.tm_mon; rt.tm_mday = tm.tm_mday;
		rt.tm_hour = tm.tm_hour; rt.tm_min = tm.tm_min; rt.tm_sec = tm.tm_sec;
		if (ioctl(fd, RTC_SET_TIME, &rt) != 0)
			fprintf(stderr, "clock: hardware clock: %s\n", strerror(errno));
		close(fd);
	}
#endif
	return true;
}

void plat_clock_zone(const char *id)
{
	if (!id || !id[0]) return;
	setenv("TZ", id, 1);
	tzset();
}
