/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Diatom transport: the launcher's side of the socket to the resident
 * emulator. Nothing in it knows which device it runs on. */
#include "device.h"
#include "platform.h"
#include "perf.h"

#include <dirent.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <sys/un.h>
#include <unistd.h>

/* ChaOS: for the next RUN only (plat_resident_set_play) */
static char g_play_map[512];
static bool g_play_rewind;
static char g_play_mode[16];     /* Display Mode, Diatom's name: "integer" */
static char g_play_tz[64];
static bool g_corelog;            /* ChaOS: Logging > Emulator Details */
/* ChaOS: Logging > Performance (perf.h): Diatom read at RUN and at EXIT only,
 * never during the game */
static bool      g_perf;
static perf_snap g_perf_idle0, g_perf_run0;   /* since the last game ended; since RUN */
static char      g_perf_core[64];
static pid_t     g_perf_pid;                  /* whose idle0 it is: Diatom restarts */

void plat_resident_set_perf(bool on) { g_perf = on; }

static pid_t diatom_pid(void);   /* below: launch.sh's pid file, checked */

static void perf_at_run(const char *core)
{
	perf_snap now;
	pid_t pid = diatom_pid();
	const char *b = strrchr(core, '/');
	int cpu;

	snprintf(g_perf_core, sizeof g_perf_core, "%s", b ? b + 1 : core);
	if (strstr(g_perf_core, "_libretro.so")) *strstr(g_perf_core, "_libretro.so") = '\0';
	if (!perf_read(pid, &now)) { fprintf(stderr, "perf: %s: Diatom can't be read\n", g_perf_core); return; }
	cpu = g_perf_idle0.ok && g_perf_pid == pid ? perf_cpu_pct(&g_perf_idle0, &now) : -1;
	g_perf_pid = pid;
	if (cpu >= 0)
		fprintf(stderr, "perf: Diatom idle: RAM %ld MB, CPU %d%% of one core since the last game\n",
		        now.rss_kb / 1024, cpu);
	else
		fprintf(stderr, "perf: Diatom idle: RAM %ld MB\n", now.rss_kb / 1024);
	perf_reset_peak(pid);
	g_perf_run0 = now;
}

static void perf_at_exit(void)
{
	perf_snap now;
	char gpu[64];
	int cpu;

	if (!g_perf_run0.ok || !perf_read(diatom_pid(), &now)) return;
	cpu = perf_cpu_pct(&g_perf_run0, &now);
	perf_gpu(gpu, sizeof gpu);
	fprintf(stderr, "perf: %s in game %us: CPU %d%% of one core (%d cores), RAM %ld MB, peak %ld MB, GPU %s\n",
	        g_perf_core, (now.ms - g_perf_run0.ms) / 1000, cpu, perf_cores(),
	        now.rss_kb / 1024, now.hwm_kb / 1024, gpu);
	g_perf_run0.ok = false;
	g_perf_idle0 = now;
}
static int  g_play_stick = -1;    /* ChaOS: Left Stick as D-Pad for the next game, -1 none */       /* the player's zone, an id such as "America/New_York" */
static char g_play_cheats[1024]; /* the cheats on, as a file for Diatom, or "" */

/* One connection, held across games. Diatom is fine with that - it is the
 * fifo pair that needed reopening per game - and holding it means peer death
 * is a POLLHUP here rather than a pid file that lies after a crash. */
static int    dsock = -1;
static char   dbuf[4096];
static size_t dused;
static char   d_preview[1024];
/* ChaOS: the panel as it stood at the pause, with shader and overlay, or
 * "" for none this pause. Take Screenshot keeps it. */
static char   d_glass[1024];
static SDL_Rect d_rect;
static bool     d_rect_known;

/* ChaOS: the look Diatom is given with the next game - the shader settings
 * file and the overlay file, empty for none - and the shaded pause frame it
 * last wrote, empty when the game is not shaded. */
static char     d_look_cfg[512], d_look_dtov[512];
static int      d_look_dx, d_look_dy;   /* ChaOS: the overlay's window, off centre */
static bool     d_look_over;            /* ChaOS: laid over the picture too */
static int      d_sent_dx, d_sent_dy;   /* ChaOS: the offset Diatom has now */
static char     d_shaded[1024];
static plat_shade_speed d_speed;
static bool     d_speed_known;
static int    d_pend_vol = -1, d_pend_vol_n;      /* LEVEL events, held until */
static int    d_pend_bri = -1, d_pend_bri_n;      /* EXIT hands levels back  */
/* Diatom's QUIET: what the launcher wants, and what this connection was last
 * told. -1 is "never told", which a new connection is. */
static int    d_quiet, d_quiet_said = -1;
static int    d_lowbat, d_lowbat_said = -1;
/* Diatom's CHANNELS, the same way: what the launcher wants, and what this
 * connection was last told, "" being never. */
static char   d_chan[8] = "stereo", d_chan_said[8];

/* ChaOS: another program in Diatom's place (plat_resident_other) */
static char     d_other[108];
static unsigned d_stop_ms = 5000;

const char *plat_resident_socket(void)
{
	if (d_other[0]) return d_other;
	{
	const char *v = getenv("TORTOS_DIATOM_SOCKET");
	return v ? v : "/tmp/diatom.sock";
	}
}

static void dclose(void)
{
	if (dsock >= 0) close(dsock);
	dsock = -1;
	dused = 0;
}

static unsigned d_told;
unsigned plat_resident_told(void) { return d_told; }

static bool dsend(const char *fmt, ...)
{
	char line[2048];
	va_list ap;
	int n;

	if (dsock < 0) return false;
	d_told++;
	va_start(ap, fmt);
	n = vsnprintf(line, sizeof line - 1, fmt, ap);
	va_end(ap);
	if (n < 0) return false;
	if (n >= (int)sizeof line - 1) n = (int)sizeof line - 2;
	if (n == 0 || line[n - 1] != '\n') line[n++] = '\n';
	/* send and MSG_NOSIGNAL, not write. Nothing in this process ignores
	 * SIGPIPE, so a write into a connection Diatom had closed - it restarted,
	 * or a newer client displaced this one - killed the launcher outright,
	 * and launch.sh had to bring it back. A closed socket is an answer here,
	 * not a crash: the next call connects again. */
	if (send(dsock, line, (size_t)n, MSG_NOSIGNAL) != n) { dclose(); return false; }
	return true;
}

/* One line, or NULL after timeout_ms with nothing complete. -1 blocks. */
static char *dline(int timeout_ms)
{
	static char out[2048];

	for (;;) {
		char *nl = memchr(dbuf, '\n', dused);
		struct pollfd p = { dsock, POLLIN, 0 };
		ssize_t n;

		if (nl) {
			size_t len = (size_t)(nl - dbuf);
			if (len >= sizeof out) len = sizeof out - 1;
			memcpy(out, dbuf, len);
			out[len] = '\0';
			memmove(dbuf, nl + 1, dused - (size_t)(nl - dbuf) - 1);
			dused -= (size_t)(nl - dbuf) + 1;
			return out;
		}
		if (dsock < 0) return NULL;
		if (poll(&p, 1, timeout_ms) <= 0) return NULL;
		n = read(dsock, dbuf + dused, sizeof dbuf - dused);
		if (n <= 0) { dclose(); return NULL; }
		dused += (size_t)n;
	}
}

/* launch.sh writes the pid when it starts Diatom. Verified against
 * /proc/<pid>/cmdline before any signal is sent: a stale file after a crash
 * and respawn would otherwise aim SIGTERM at whoever inherited the number. */
static pid_t diatom_pid(void)
{
	char path[64], cmd[256];
	FILE *f = fopen("/tmp/diatom.pid", "r");
	long v = 0;
	int fd, n;

	if (!f) return -1;
	if (fscanf(f, "%ld", &v) != 1) v = 0;
	fclose(f);
	if (v <= 0) return -1;

	snprintf(path, sizeof path, "/proc/%ld/cmdline", v);
	fd = open(path, O_RDONLY);
	if (fd < 0) return -1;
	n = (int)read(fd, cmd, sizeof cmd - 1);
	close(fd);
	if (n <= 0) return -1;
	cmd[n] = '\0';
	return strstr(cmd, "diatom") ? (pid_t)v : -1;
}

/* ChaOS: READY's proto=, the protocol this Diatom speaks */
static int d_proto;

static char d_audio_dev[128];
static bool d_audio_known;

/* Bumped on every successful connect. State the launcher pushed into a PREVIOUS
 * Diatom has to be pushed again into a new one, and this is how a caller tells
 * "still the same emulator" from "a different one that knows nothing". */
static unsigned d_generation;

unsigned plat_resident_generation(void) { return d_generation; }

/* Connect if not connected, and cope with what READY says. state=running
 * means a previous launcher died mid-game and this one just started: the
 * game on screen is real, but this launcher believes it owns the display, so
 * end the session and start clean rather than draw over live output. */
static bool dconnect(void)
{
	struct sockaddr_un a;
	const char *path = plat_resident_socket();
	char *l;

	if (dsock >= 0) return true;
	if (!path) return false;

	/* A new socket may be a new Diatom, which starts on its default output.
	 * Forgetting what the old one reported is what stops the launcher from
	 * believing a sink that this process was never told about. The generation
	 * bump is how a caller notices the same thing without polling for it. */
	d_audio_known = false;
	d_audio_dev[0] = '\0';
	d_quiet_said = -1;
	d_lowbat_said = -1;
	d_chan_said[0] = '\0';
	d_generation++;

	dsock = socket(AF_UNIX, SOCK_STREAM, 0);
	if (dsock < 0) return false;
	memset(&a, 0, sizeof a);
	a.sun_family = AF_UNIX;
	snprintf(a.sun_path, sizeof a.sun_path, "%s", path);
	if (connect(dsock, (struct sockaddr *)&a, sizeof a) != 0) { dclose(); return false; }

	while ((l = dline(400))) {
		if (strncmp(l, "READY", 5) == 0) {
			/* ChaOS: which protocol, so a feature is offered only by a
			 * Diatom that has it (Undo Load is 11) */
			{
				const char *pv = strstr(l, "proto=");

				d_proto = pv ? atoi(pv + 6) : 0;
			}
			if (strstr(l, "state=running")) {
				unsigned t0 = plat_now_ms();
				fprintf(stderr, "diatom: had a game running; stopping it\n");
				dsend("STOP");
				while ((l = dline(500)) || plat_now_ms() - t0 < 4000)
					if (l && strncmp(l, "EXIT", 4) == 0) break;
			}
			return true;
		}
	}
	/* No READY inside the window: not our protocol on the other end. */
	dclose();
	return false;
}

bool plat_resident_ready(void)
{
	return dconnect();
}

/* Is a Diatom running at all? Only the resident can be, at a launch: the
 * standalone fallback runs one game at a time, from here. */
static bool diatom_running(void)
{
	DIR *proc = opendir("/proc");
	struct dirent *e;
	bool found = false;

	while (proc && !found && (e = readdir(proc))) {
		char path[300], comm[32] = { 0 };
		int fd;

		if (e->d_name[0] < '1' || e->d_name[0] > '9') continue;
		snprintf(path, sizeof path, "/proc/%s/comm", e->d_name);
		if ((fd = open(path, O_RDONLY | O_CLOEXEC)) < 0) continue;
		if (read(fd, comm, sizeof comm - 1) > 0 && !strcmp(comm, "diatom\n"))
			found = true;
		close(fd);
	}
	if (proc) closedir(proc);
	return found;
}

/* A game resumed at boot launches about as soon as the resident Diatom is up
 * to answer, and lost that race now and then: it ran in the standalone
 * fallback, which has no socket, so no in-game menu and no following the
 * sound to a DAC that appeared after it - seen on the GKD Pixel 2,
 * 2026-10-05. So while a Diatom is running, it is waited for; with none
 * running, the fallback is at once, as before. */
bool plat_resident_await(unsigned max_ms, unsigned *waited_ms)
{
	unsigned t0 = plat_now_ms();

	*waited_ms = 0;
	while (!dconnect()) {
		if (plat_now_ms() - t0 >= max_ms || !diatom_running()) return false;
		usleep(20000);
	}
	*waited_ms = plat_now_ms() - t0;
	return true;
}



static void (*d_on_unlock)(int id);

void plat_resident_on_unlock(void (*fn)(int id)) { d_on_unlock = fn; }

static void (*d_on_speed)(int x);

void plat_resident_on_speed(void (*fn)(int x)) { d_on_speed = fn; }
static void (*d_on_shot)(const char *path);
static void (*d_on_rewind)(void);
void plat_resident_on_rewind(void (*fn)(void)) { d_on_rewind = fn; }
void plat_resident_on_shot(void (*fn)(const char *path)) { d_on_shot = fn; }

/* ChaOS: the state chords (HOTKEY) and the answers to SAVE, LOAD and
 * UNDOLOAD, whether the chords or the menu sent them */
static void (*d_on_hotkey)(const char *line);
static void (*d_on_state)(const char *line);
void plat_resident_on_hotkey(void (*fn)(const char *line)) { d_on_hotkey = fn; }
void plat_resident_on_state(void (*fn)(const char *line)) { d_on_state = fn; }
int plat_resident_proto(void) { return d_proto; }
static void (*d_on_tick)(void);
static bool (*d_battery_empty)(void);

static bool (*d_ask_pause)(void);
void plat_resident_on_ask_pause(bool (*fn)(void)) { d_ask_pause = fn; }
void plat_resident_on_tick(void (*fn)(void)) { d_on_tick = fn; }
void plat_resident_on_battery_empty(bool (*fn)(void)) { d_battery_empty = fn; }

/* Has THIS GAME reported RUNNING yet?
 *
 * A session-long fact, so it cannot live in diatom_wait: the launcher calls
 * that in a loop, returning to it after every in-game menu, and a local reset
 * to 0 on each re-entry made a running game look like one that never started.
 * The cost was not cosmetic - see the ERROR arm in diatom_wait. */
static int d_got_running;
/* ChaOS: why the last game didn't start, from Diatom's ERROR before RUNNING
 * ("" when it did, or said nothing) */
static char d_error[160];

void plat_resident_other(const char *socket, unsigned stop_ms)
{
	dclose();
	snprintf(d_other, sizeof d_other, "%s", socket);
	d_stop_ms = stop_ms;
	d_got_running = 0;
	d_error[0] = d_preview[0] = d_glass[0] = d_shaded[0] = '\0';
	d_speed_known = d_rect_known = false;
	d_pend_vol = d_pend_bri = -1;
	plat_set_power_pressed(false);
}

bool plat_resident_send(const char *tag, const char *core, const char *rom,
                        const char *resume, const char *exit_state,
                        const char *preview,
                        int console, const char *cheevos)
{
	plat_set_power_pressed(false);
	/* A new game has not reported RUNNING yet. Cleared HERE rather than in
	 * diatom_wait, because the launcher re-enters that after every in-game
	 * menu and the answer must survive those. */
	d_got_running = 0;
	d_error[0] = '\0';

	{
		char *l;
		int vol, bri;

		if (!dconnect()) return false;
		while ((l = dline(0))) { }                 /* drop stale events */
		/* The drain is also what finds a connection Diatom closed under us:
		 * it reads the EOF and closes our end. Connect again rather than
		 * send a game into nothing - which failed the first launch after
		 * Diatom restarted, or after something displaced this connection. */
		if (!dconnect()) return false;
		d_preview[0] = '\0';
		d_glass[0] = '\0';
		d_shaded[0] = '\0';
		d_speed_known = false;
		d_rect_known = false;
		d_pend_vol = d_pend_bri = -1;

		/* Before RUN, not after. mgba_sgb_borders and mgba_use_bios are both
		 * marked (Restart) by the core, meaning they are read during
		 * retro_load_game; a SETOPT that arrives after the game is up applies
		 * to the NEXT launch and looks like it did nothing. Diatom holds a
		 * value for a key the active core has not declared and applies it when
		 * one does, so sending the whole list every time is correct. */
		{
			int i;
			for (i = 0; i < plat_coreopt_count(tag); i++) {
				const char *kv = plat_coreopt(tag, i), *eq = strchr(kv, '=');
				if (!eq) continue;
				dsend("SETOPT\tkey=%.*s\tvalue=%s",
				      (int)(eq - kv), kv, eq + 1);
			}
			/* ChaOS: and this game's own (gamecore.h), after the folder's,
			 * so they win */
			for (i = 0; i < plat_coreopt_game_count(); i++) {
				const char *kv = plat_coreopt_game_at(i), *eq = strchr(kv, '=');

				if (eq) dsend("SETOPT\tkey=%.*s\tvalue=%s", (int)(eq - kv), kv, eq + 1);
			}
		}

		/* Quiet BEFORE RUN, and on every RUN. Diatom holds it across RUN,
		 * so sent first it is in force from the game's first sample - a
		 * game started while music plays never makes a sound - and sent
		 * every time, a resident that restarted cannot start loud. */
		if (dsend("SETQUIET\ton=%d", d_quiet)) d_quiet_said = d_quiet;
		/* The channels for quiet's reasons: before RUN, so the first sample is
		 * already in the right ear, and every time, so a resident that
		 * restarted cannot start in stereo for a player who hears with one. */
		if (dsend("SETCHANNELS\tmode=%s", d_chan))
			snprintf(d_chan_said, sizeof d_chan_said, "%s", d_chan);
		/* The low-battery disc for quiet's reasons too:
		 * a game started on a low battery shows it from its first frame. */
		if (dsend("SETLOWBATTERY\ton=%d\tblink=%d", d_lowbat > 0, d_lowbat == 2))
			d_lowbat_said = d_lowbat;

		/* ChaOS: the shader and the overlay before RUN, on every RUN, so the
		 * first frame is drawn with them and nothing is left over from the
		 * last game. An empty path is none. A Diatom without them ignores
		 * the verbs, which its protocol promises for unknown ones. */
		dsend("SETSHADER\tpath=%s", d_look_cfg);
		dsend("SETBEZEL\tpath=%s\tdx=%d\tdy=%d\tover=%d", d_look_dtov, d_look_dx, d_look_dy,
		      d_look_over ? 1 : 0);
		d_sent_dx = d_look_dx;
		d_sent_dy = d_look_dy;

		/* console and cheevos on RUN rather than after it, so a set is
		 * watched from the first frame - an achievement can fire in the
		 * opening seconds and Diatom cannot evaluate what it has not been
		 * given yet. Both are ignored by an older Diatom, which is what
		 * its protocol promises about unknown keys. */
		/* The display goes to Diatom before the game does: it presents its
		 * first frame as soon as the load is done, and cannot while this
		 * process holds it. */
		if (g_perf) perf_at_run(core);
		device_display_release();
		/* ChaOS: `mode=`, the console's Display Mode, on the RUN itself so
		 * the first frame is drawn that way (ChaOS-diatom reads it there) */
		if (!dsend("RUN\tcore=%s\trom=%s\ttag=%s"
		           "\tresume=%s\texit_state=%s\tpreview=%s"
		           "\tconsole=%d\tcheevos=%s%s%s%s%s%s",
		           core, rom, tag,
		           resume ? resume : "", exit_state ? exit_state : "",
		           preview ? preview : "",
		           console, cheevos ? cheevos : "",
		           g_play_mode[0] ? "\tmode=" : "", g_play_mode,
		           g_play_tz[0] ? "\ttz=" : "", g_play_tz,
		           g_corelog ? "\tcorelog=1" : "")) {
			device_display_take();      /* no game is coming */
			return false;
		}

		/* AFTER RUN, never before: RUN resets the map to identity (so a table
		 * sent for one game cannot silently govern the next), and a map sent
		 * first would be discarded by the very launch it was meant for. The
		 * race is benign - no input reaches a core before RUNNING, which
		 * Diatom emits once the load completes.
		 *
		 * Logged either way. A map that does nothing looks identical to one
		 * that was never sent, one that was refused, and a test rig that could
		 * not press the button - which cost an hour on 2026-08-31. Diatom logs
		 * the receiving half for the same reason. */
		{
			/* ChaOS: the player's Button Mapping when there is one, the
			 * console's turbo otherwise; and rewind */
			const char *tm = g_play_map[0] ? g_play_map : plat_turbo_map(tag);
			fprintf(stderr, "map: %s %s\n", tag ? tag : "?",
			        tm && *tm ? tm : "(none)");
			if (tm && *tm) dsend("SETMAP\tmap=%s", tm);
			dsend("SETREWIND\ton=%d", g_play_rewind ? 1 : 0);
			/* ChaOS: the game's cheats, when any are on */
			if (g_play_cheats[0]) dsend("SETCHEATS\tpath=%s", g_play_cheats);
			/* ChaOS: the Brick Pro's Left Stick as D-Pad */
			if (g_play_stick >= 0) dsend("SETSTICKDPAD\ton=%d", g_play_stick);
			g_play_stick = -1;
			g_play_map[0] = '\0';
			g_play_rewind = false;
			g_play_cheats[0] = '\0';
		}

		/* The launcher owns levels while it draws, and it is done drawing
		 * the moment the game is up - so the last thing it does is hand
		 * over WHERE THE LEVELS ARE. Without this, a game starts at whatever
		 * the mixer was left at rather than at the volume the shelf shows.
		 *
		 * `count` is POSITIONS, not the top index - Diatom answers with
		 * BRIGHT_LEVELS + 1 and rescales by it. Brightness said 11 for a
		 * twelve-rung ladder, so every level handed to a game arrived one rung
		 * too bright, and the inbound rescale then took a rung off on the way
		 * back. The two canceled often enough to look like nothing was wrong.
		 * Both are written off the shared maxima now. */
		vol = plat_volume_get();
		bri = plat_brightness_get();
		if (vol >= 0) dsend("SETLEVEL\tkind=volume\tindex=%d\tcount=%d",
		                    vol, plat_volume_max() + 1);
		if (bri >= 0) dsend("SETLEVEL\tkind=brightness\tindex=%d\tcount=%d",
		                    bri, PLAT_BRIGHT_MAX + 1);
		/* And the mute, ON EVERY RUN and not only when it changes. A state
		 * sent only on transition is wrong exactly once - the first time -
		 * which here means a game started with the switch already down comes
		 * up loud. */
		dsend("SETMUTE\ton=%d", plat_muted() ? 1 : 0);
		return true;
	}

}

void plat_resident_quiet(bool on)
{
	d_quiet = on ? 1 : 0;
	/* Only over a connection that exists. Asking to connect for this would
	 * start nothing useful - with no connection there is no game to quiet,
	 * and the next RUN sends it anyway. */
	if (dsock >= 0 && d_quiet != d_quiet_said && dsend("SETQUIET\ton=%d", d_quiet))
		d_quiet_said = d_quiet;
}

void plat_resident_low_battery(int level)
{
	d_lowbat = level;
	/* Only over a connection that exists, as quiet: with none there is no game
	 * to draw it over, and the next RUN sends it anyway. */
	if (dsock >= 0 && d_lowbat != d_lowbat_said &&
	    dsend("SETLOWBATTERY\ton=%d\tblink=%d", d_lowbat > 0, d_lowbat == 2))
		d_lowbat_said = d_lowbat;
}

void plat_resident_channels(const char *mode)
{
	snprintf(d_chan, sizeof d_chan, "%s", mode && mode[0] ? mode : "stereo");
	/* Only over a connection that exists, as quiet: the next RUN sends it. */
	if (dsock >= 0 && strcmp(d_chan, d_chan_said) &&
	    dsend("SETCHANNELS\tmode=%s", d_chan))
		snprintf(d_chan_said, sizeof d_chan_said, "%s", d_chan);
}

bool plat_resident_line(const char *fmt, ...)
{
	char line[1600];
	va_list ap;

	/* Connect if we are not already. dsend refuses on a closed socket, and
	 * before the first game of a session there IS no socket - the connection
	 * was only ever made by plat_resident_send on the way into a game.
	 *
	 * That made every state write from the shelf a silent no-op. Audio
	 * output is the first state the launcher sets while nothing is
	 * running, and it spent 2026-09-05 announcing routes in the log that
	 * Diatom had never been told about, because the line went nowhere and
	 * nobody looked at the return.
	 *
	 * Cheap when it fails: connecting to a unix socket that is not there
	 * returns immediately. */
	if (!dconnect()) return false;

	va_start(ap, fmt);
	vsnprintf(line, sizeof line, fmt, ap);
	va_end(ap);
	/* RESUME hands the display back to the game, which presents the moment it
	 * reads the line: let go first, the same as before RUN. */
	if (!strncmp(line, "RESUME", 6)) device_display_release();
	/* ChaOS: every line to Diatom in the log - a save, a load, a reset, a
	 * disc, a setting - with anything that could be a secret hidden */
	{
		static const char *const hide[] = { "password=", "pass=", "token=", "key=", "apikey=", NULL };
		char shown[1600];
		int h;

		snprintf(shown, sizeof shown, "%s", line);
		for (h = 0; hide[h]; h++) {
			char *v = strstr(shown, hide[h]);

			while (v) {
				char *end, *val = v + strlen(hide[h]);

				end = strchr(val, '\t');
				if (*val) {
					memmove(val + 3, end ? end : val + strlen(val), strlen(end ? end : val + strlen(val)) + 1);
					memcpy(val, "***", 3);
				}
				v = strstr(val, hide[h]);
			}
		}
		for (h = 0; shown[h]; h++) if (shown[h] == '\t') shown[h] = ' ';
		fprintf(stderr, "to %s: %s\n", d_other[0] ? "deadcast" : "diatom", shown);
	}
	if (dsend("%s", line)) return true;
	/* Closed under us - Diatom restarted, or a newer client displaced this
	 * connection. dsend has closed our end, so this is a fresh connection,
	 * and nothing of the line reached the old one to repeat. */
	if (!dconnect()) return false;
	return dsend("%s", line);
}

const char *plat_resident_last_preview(void) { return d_preview; }
const char *plat_resident_error(void) { return d_error; }

/* ChaOS: the panel at the last pause, or "" when Diatom sent none. */
const char *plat_resident_last_glass(void) { return d_glass; }
void plat_resident_set_glass(const char *path) { snprintf(d_glass, sizeof d_glass, "%s", path); }

static void d_note_level(const char *l);
static void d_note_audio(const char *l);
static void d_note_display(const char *l);

void plat_resident_set_stick(int on) { g_play_stick = on; }

/* ChaOS: the DualShock's ANALOG button (Diatom's PRESSANALOG, proto=13) */
bool plat_resident_press_analog(void)
{
	return d_proto >= 13 && plat_resident_line("PRESSANALOG");
}
void plat_resident_set_corelog(bool on) { g_corelog = on; }

void plat_resident_set_play(const char *map, bool rewind)
{
	snprintf(g_play_map, sizeof g_play_map, "%s", map ? map : "");
	g_play_rewind = rewind;
}

void plat_resident_set_cheats(const char *path)
{
	snprintf(g_play_cheats, sizeof g_play_cheats, "%s", path ? path : "");
}

/* ChaOS: cheats, mid-game. Diatom answers CHEATS with what it took; this is
 * only called paused, where nothing else can be in flight but levels. */
/* ChaOS: the answers to SAVE, LOAD and UNDOLOAD go to main.c whoever reads
 * them - the wait loop, or one of the readers below while the menu is open
 * (a MENU+R1 then a quick MENU: the save's answer comes after PAUSED, and the
 * disc question as the menu opens would have dropped it). True if it was one. */
static bool d_note_state(const char *l)
{
	if (strncmp(l, "SAVED\t", 6) && strncmp(l, "LOADED\t", 7) && strcmp(l, "UNDONE") &&
	    !(strncmp(l, "ERROR", 5) == 0 &&
	      (strstr(l, "code=save_failed") || strstr(l, "code=state_rejected") ||
	       strstr(l, "code=undo_failed"))))
		return false;
	if (d_on_state) d_on_state(l);
	return true;
}

bool plat_resident_sync_cheats(const char *path, int timeout_ms)
{
	unsigned t0 = SDL_GetTicks();
	char *l;

	if (dsock < 0) return false;
	if (!plat_resident_line("SETCHEATS\tpath=%s", path ? path : "")) return false;
	while ((int)(SDL_GetTicks() - t0) < timeout_ms) {
		l = dline(timeout_ms);
		if (!l) break;
		if (strncmp(l, "CHEATS", 6) == 0) return true;
		if (d_note_state(l)) continue;
		if (strncmp(l, "LEVEL\t", 6) == 0) d_note_level(l);
		else if (strncmp(l, "AUDIO\t", 6) == 0) d_note_audio(l);
		else if (strncmp(l, "DISPLAY\t", 8) == 0) d_note_display(l);
	}
	return false;
}

/* ChaOS: the discs of a game on more than one. `set` >= 0 puts that disc in
 * first (SETDISC), -1 only asks (DISC); either way Diatom answers DISC with
 * how many there are and which is in. Called paused, as the cheats are. */
bool plat_resident_disc(int set, int *count, int *index, int timeout_ms)
{
	unsigned t0 = SDL_GetTicks();
	char *l;

	*count = 0;
	*index = -1;
	if (dsock < 0) return false;
	if (set >= 0 ? !plat_resident_line("SETDISC\tindex=%d", set)
	             : !plat_resident_line("DISC")) return false;
	while ((int)(SDL_GetTicks() - t0) < timeout_ms) {
		l = dline(timeout_ms);
		if (!l) break;
		if (strncmp(l, "DISC\t", 5) == 0) {
			const char *c = strstr(l, "count="), *i = strstr(l, "index=");
			if (c) *count = atoi(c + 6);
			if (i) *index = atoi(i + 6);
			return true;
		}
		if (d_note_state(l)) continue;
		if (strncmp(l, "LEVEL\t", 6) == 0) d_note_level(l);
		else if (strncmp(l, "AUDIO\t", 6) == 0) d_note_audio(l);
		else if (strncmp(l, "DISPLAY\t", 8) == 0) d_note_display(l);
	}
	return false;
}

/* "\tkey=value" of a line into `out`, whole or cut to it */
static void d_text(const char *l, const char *key, char *out, size_t n)
{
	const char *p = strstr(l, key);

	out[0] = '\0';
	if (!p) return;
	p += strlen(key);
	snprintf(out, n, "%.*s", (int)strcspn(p, "\t\r\n"), p);
}

/* ChaOS: Deadcast's picture as a changed option makes it, with its menu up:
 * REDRAW, which leaves fb0's rows given alone, then its PREVIEW and PAUSED
 * again. True once it is paused again; whether the picture is a new one, in
 * `fresh` */
bool plat_resident_redraw(int row, int rows, bool *fresh, int timeout_ms)
{
	unsigned t0 = SDL_GetTicks();
	char *l;

	*fresh = false;
	if (dsock < 0 || !plat_resident_line("REDRAW\trow=%d\trows=%d", row, rows)) return false;
	while ((int)(SDL_GetTicks() - t0) < timeout_ms) {
		l = dline(timeout_ms);
		if (!l) break;
		if (strncmp(l, "PREVIEW\t", 8) == 0) *fresh = true;   /* the same file */
		else if (strcmp(l, "PAUSED") == 0) return true;
		else (void)d_note_state(l);
	}
	fprintf(stderr, "dreamcast: no picture came back for the menu\n");
	return false;
}

int plat_resident_options(plat_option *out, int max, int timeout_ms)
{
	unsigned t0 = SDL_GetTicks();
	int want = -1, n = 0;
	char *l;

	if (dsock < 0 || !plat_resident_line("OPTIONS")) return 0;
	while ((want < 0 || n < want) && (int)(SDL_GetTicks() - t0) < timeout_ms) {
		l = dline(timeout_ms);
		if (!l) break;
		if (strncmp(l, "OPTIONS\t", 8) == 0) {
			const char *c = strstr(l, "count=");

			want = c ? atoi(c + 6) : 0;
			if (want > max) want = max;
			n = 0;
		} else if (strncmp(l, "OPTION\t", 7) == 0 && want > 0 && n < want) {
			plat_option *o = &out[n++];
			char v[16];

			d_text(l, "\tkey=", o->key, sizeof o->key);
			d_text(l, "\tname=", o->name, sizeof o->name);
			d_text(l, "\tdesc=", o->desc, sizeof o->desc);
			d_text(l, "\tvalues=", o->values, sizeof o->values);
			d_text(l, "\tlabels=", o->labels, sizeof o->labels);
			d_text(l, "\tvalue=", v, sizeof v);
			o->value = atoi(v);
			d_text(l, "\tflag=", v, sizeof v);
			o->flag = v[0] == '1';
		} else {
			(void)d_note_state(l);
		}
	}
	return n;
}

void plat_resident_set_display(const char *mode)
{
	snprintf(g_play_mode, sizeof g_play_mode, "%s", mode ? mode : "");
}

/* The player's zone, so a game's clock reads it: Diatom is started with no zone
 * of its own, and a game's localtime would otherwise be UTC. */
void plat_resident_set_zone(const char *tz)
{
	snprintf(g_play_tz, sizeof g_play_tz, "%s", tz ? tz : "");
}

void plat_resident_set_look(const char *shader_cfg, const char *bezel, int dx, int dy, bool over)
{
	d_look_over = bezel && *bezel && over;
	d_look_dx = bezel && *bezel ? dx : 0;
	d_look_dy = bezel && *bezel ? dy : 0;
	snprintf(d_look_cfg, sizeof d_look_cfg, "%s", shader_cfg ? shader_cfg : "");
	snprintf(d_look_dtov, sizeof d_look_dtov, "%s", bezel ? bezel : "");
}

const char *plat_resident_last_shaded(void) { return d_shaded[0] ? d_shaded : NULL; }

bool plat_resident_shade_speed(plat_shade_speed *out)
{
	if (!d_speed_known) return false;
	*out = d_speed;
	return true;
}

void plat_resident_demo_speed(const plat_shade_speed *s)
{
	d_speed = *s;
	d_speed_known = true;
}

/* A field's number, or def when the line has none. */
static double d_field(const char *l, const char *key, double def)
{
	const char *p = strstr(l, key);
	return p ? atof(p + strlen(key)) : def;
}

/* "SHADED\tpath=/tmp/x.bmp\tx=...\tshade_ms=4.10\tbusy_ms=9.80\tframe_ms=16.74
 * \tmeasured=1", or a bare "SHADED" for none. An older Diatom sends no speed. */
static void d_note_shaded(const char *l)
{
	const char *p = strstr(l, "path=");

	d_shaded[0] = '\0';
	d_speed_known = false;
	if (!p) return;
	d_speed.shade_ms = d_field(l, "\tshade_ms=", -1);
	d_speed.busy_ms  = d_field(l, "\tbusy_ms=", -1);
	d_speed.frame_ms = d_field(l, "\tframe_ms=", -1);
	d_speed.measured = d_field(l, "\tmeasured=", 0) != 0;
	d_speed_known = d_speed.shade_ms >= 0 && d_speed.frame_ms > 0;
	snprintf(d_shaded, sizeof d_shaded, "%s", p + 5);
	d_shaded[strcspn(d_shaded, "\t\r\n")] = '\0';
}

bool plat_resident_sync_shaded(int timeout_ms)
{
	unsigned t0 = SDL_GetTicks();
	char *l;

	if (dsock < 0) return false;
	while ((int)(SDL_GetTicks() - t0) < timeout_ms) {
		l = dline(timeout_ms);
		if (!l) break;
		if (strncmp(l, "SHADED", 6) == 0) { d_note_shaded(l); return true; }
		if (d_note_state(l)) continue;
		if (strncmp(l, "LEVEL\t", 6) == 0) d_note_level(l);
		else if (strncmp(l, "AUDIO\t", 6) == 0) d_note_audio(l);
		else if (strncmp(l, "DISPLAY\t", 8) == 0) d_note_display(l);
	}
	return false;
}

/* Block until the game is over, watching the power button throughout -- the
 * same job plat_run does for the one-shot binary, except the signal ends the
 * GAME rather than the process, so residency survives to serve the next one. */
/* One LEVEL line: "LEVEL\tkind=volume\tindex=8\tcount=21". The values are
 * held rather than applied - Diatom owns the hardware while the game runs,
 * and applying over the top is exactly the fight the state plane exists to
 * end. They are applied when EXIT or PAUSED hands ownership back. */
/* Where Diatom says the sound ACTUALLY is. Not necessarily where it was told
 * to put it: a sink that will not open, or one that died under it, makes the
 * port fall back and say so. Reported to the launcher so a menu can show the
 * truth instead of the request. */
static void d_note_audio(const char *l)
{
	const char *d = strstr(l, "device=");

	if (!d) return;
	snprintf(d_audio_dev, sizeof d_audio_dev, "%s", d + 7);
	d_audio_dev[strcspn(d_audio_dev, "\r\n")] = '\0';
	d_audio_known = true;
}

int plat_resident_volume(int *count)
{
	if (count) *count = d_pend_vol_n;
	return d_pend_vol_n > 1 ? d_pend_vol : -1;
}

void plat_resident_audio_asked(void) { d_audio_known = false; }

bool plat_resident_audio(char *out, size_t cap)
{
	if (!d_audio_known) return false;
	if (out && cap) snprintf(out, cap, "%s", d_audio_dev);
	return true;
}

static void d_note_level(const char *l)
{
	const char *k = strstr(l, "kind=");
	const char *i = strstr(l, "index=");
	const char *c = strstr(l, "count=");
	int idx, cnt;

	if (!k || !i || !c) return;
	idx = atoi(i + 6);
	cnt = atoi(c + 6);
	if (cnt < 2) return;
	if (strncmp(k + 5, "volume", 6) == 0)          { d_pend_vol = idx; d_pend_vol_n = cnt; }
	else if (strncmp(k + 5, "brightness", 10) == 0) { d_pend_bri = idx; d_pend_bri_n = cnt; }
}

/* "CHEEVO\tid=24698\tstate=unlocked". Diatom sends this the moment a
 * condition fires, which is mid-game, when the emulator owns the display and
 * this process cannot draw a thing. So it is recorded and shown at the next
 * moment the launcher owns the screen: the in-game menu, or the shelf. */
static void d_note_cheevo(const char *l)
{
	const char *i = strstr(l, "id=");
	const char *st = strstr(l, "state=");

	if (!i || !st) return;
	if (strncmp(st + 6, "unlocked", 8) != 0) return;
	if (d_on_unlock) d_on_unlock(atoi(i + 3));
}

/* "DISPLAY\tmode=native\tfilter=nearest\trect=256x224+384+272\tsurface=1024x768"
 *
 * The rect is in Diatom's surface, which need not be the size TortOS draws at:
 * on the GKD Pixel 2 it is 640x480, and the paused frame behind the in-game
 * menu sat in the top-left 640x480 of the screen until it was scaled. Kept in
 * TortOS's units from here on. A Diatom that does not say its surface is taken
 * to be drawing at TortOS's size, which every one before the field was. The
 * edges are scaled rather than the size, so a rect that fills the surface
 * fills the screen exactly. */
static void d_note_display(const char *l)
{
	const char *r = strstr(l, "rect=");
	const char *s = strstr(l, "surface=");
	int w, h, x, y, sw = TORTOS_SCREEN_W, sh = TORTOS_SCREEN_H;

	if (!r || sscanf(r + 5, "%dx%d+%d+%d", &w, &h, &x, &y) != 4) return;
	if (w <= 0 || h <= 0) return;
	if (s && (sscanf(s + 8, "%dx%d", &sw, &sh) != 2 || sw <= 0 || sh <= 0)) return;
	d_rect.x = x * TORTOS_SCREEN_W / sw;
	d_rect.y = y * TORTOS_SCREEN_H / sh;
	d_rect.w = (x + w) * TORTOS_SCREEN_W / sw - d_rect.x;
	d_rect.h = (y + h) * TORTOS_SCREEN_H / sh - d_rect.y;
	d_rect_known = true;
}

bool plat_resident_rect(SDL_Rect *out)
{
	if (!d_rect_known) return false;
	*out = d_rect;
	return true;
}

/* Only safe while Diatom is paused, which is the only place it is called from:
 * a game that is running can send EXIT, and this would eat it. Paused, the only
 * traffic is what our own SETDISPLAY provoked. */
bool plat_resident_sync_rect(int timeout_ms)
{
	unsigned t0 = SDL_GetTicks();
	char *l;

	if (dsock < 0) return false;
	while ((int)(SDL_GetTicks() - t0) < timeout_ms) {
		l = dline(timeout_ms);
		if (!l) break;
		if (strncmp(l, "DISPLAY\t", 8) == 0) { d_note_display(l); return true; }
		if (d_note_state(l)) continue;
		if (strncmp(l, "LEVEL\t", 6) == 0) d_note_level(l);
		else if (strncmp(l, "AUDIO\t", 6) == 0) d_note_audio(l);
	}
	return false;
}

/* ChaOS: the overlay, to the paused game: SETBEZEL with its offset and
 * whether it lies over the picture (Diatom's proto=12). A changed offset moves
 * the picture, and Diatom says where (DISPLAY): read here, so the in-game
 * menu draws the paused frame there and the next sync_rect isn't answered by
 * this one's line. */
void plat_resident_set_bezel(const char *path, int dx, int dy, bool over)
{
	bool moved;

	if (!path || !*path) dx = dy = 0, over = false;
	moved = dx != d_sent_dx || dy != d_sent_dy;
	if (!dsend("SETBEZEL\tpath=%s\tdx=%d\tdy=%d\tover=%d", path ? path : "", dx, dy, over ? 1 : 0))
		return;
	d_sent_dx = dx;
	d_sent_dy = dy;
	if (moved) plat_resident_sync_rect(1000);
}

static void d_apply_levels(void)
{
	/* Through the public setters (defined below, past this point in the
	 * file): they own the device handles. Both sides use the same ladders, so
	 * `count` matches and the rescale is the identity - but it is written as a
	 * rescale anyway, because a launcher should not break if the emulator ever
	 * changes its scale.
	 *
	 * The rescale has to target THIS side's top of range. It read 10 while the
	 * brightness ladder had grown to twelve rungs, which is not the identity:
	 * a level of 7 came back as 6, and every brightness set inside a game lost
	 * a rung on the way out. That is why the maxima are in platform.h now. */
	if (d_pend_vol >= 0 && d_pend_vol_n > 1)
		plat_volume_set_pct((d_pend_vol * 100 + (d_pend_vol_n - 1) / 2)
		                    / (d_pend_vol_n - 1));
	if (d_pend_bri >= 0 && d_pend_bri_n > 1)
		plat_brightness_set((d_pend_bri * PLAT_BRIGHT_MAX + (d_pend_bri_n - 1) / 2)
		                    / (d_pend_bri_n - 1));
	d_pend_vol = d_pend_bri = -1;
}

static int diatom_wait(void)
{
	int sent_stop = 0;
	unsigned stop_at = 0, start = plat_now_ms();
	int autostop_s = getenv("TORTOS_AUTOSTOP_S") ? atoi(getenv("TORTOS_AUTOSTOP_S")) : 0;

	device_power_pressed();          /* drain stale presses */
	plat_mute_keys_begin();

	for (;;) {
		char *l;

		if (dsock < 0) return RES_DEAD;
		/* MUTE IS READ DURING A GAME TOO (ChaOS: its two keys, not the switch,
		 * which is Muse's and Lore's drawer's), and this is the half
		 * that matters: a player reaching for it is almost always reaching
		 * for it because a game is loud. plat_input_poll is not called from
		 * here, so without this it does nothing for as long as
		 * anything is playing.
		 *
		 * This loop turns every 100ms - dline's timeout - which is the whole
		 * reason the launcher can own the switch at all. An earlier design
		 * assumed this side was blocked and handed the job to the emulator.
		 *
		 * The cut reaches the game's audio because HpSpeaker Switch sits
		 * below the mixer: measured 2026-09-16 by muting a tone played from a
		 * second process while Diatom held the dmix slave. */
		if (!d_other[0]) plat_mute_keys();   /* Dreamcast's tick reads them itself */
		{
			/* Dreamcast's level is the launcher's, not Deadcast's, which
			 * knows no SETMUTE: this side puts the level back too */
			bool own = d_other[0] != 0;

			if (plat_mute_poll(own) && own && plat_port_volume_hook) plat_port_volume_hook();
		}
		while ((l = dline(d_other[0] ? 50 : 100))) {   /* its keys are the launcher's too */
			if      (strncmp(l, "RUNNING", 7) == 0) d_got_running = 1;
			/* The menu is the launcher's, and so are the levels while it is
			 * up: taken at PAUSED as at EXIT. Taken only at EXIT, a press in
			 * the menu stepped from the level before the game - seen on the
			 * GKD Pixel 2 2026-10-02, raised to 18 in a game, and the menu's
			 * first press went to 3. */
			else if (strncmp(l, "PAUSED", 6) == 0)  { d_apply_levels(); return RES_PAUSED; }
			else if (strncmp(l, "SHADED", 6) == 0) d_note_shaded(l);
			else if (strncmp(l, "PREVIEW\tpath=", 13) == 0) {
				snprintf(d_preview, sizeof d_preview, "%s", l + 13);
				d_glass[0] = '\0';   /* this pause's, until GLASS says */
			}
			else if (strncmp(l, "GLASS\tpath=", 11) == 0)
				snprintf(d_glass, sizeof d_glass, "%s", l + 11);
			else if (strncmp(l, "LEVEL\t", 6) == 0) d_note_level(l);
			else if (strncmp(l, "AUDIO\t", 6) == 0) d_note_audio(l);
			else if (strncmp(l, "DISPLAY\t", 8) == 0) d_note_display(l);
			else if (strncmp(l, "CHEEVO\t", 7) == 0) d_note_cheevo(l);
			else if (strcmp(l, "REWINDING") == 0) {
				if (d_on_rewind) d_on_rewind();
			}
			else if (strncmp(l, "SHOT\tpath=", 10) == 0) {
				if (d_on_shot) d_on_shot(l + 10);
			}
			else if (strncmp(l, "SPEED\tx=", 8) == 0) {
				if (d_on_speed) d_on_speed(atoi(l + 8));
			}
			else if (strncmp(l, "HOTKEY\t", 7) == 0) {
				if (d_on_hotkey) d_on_hotkey(l);
			}
			/* ChaOS: the DualShock's ANALOG button, pressed from the game
			 * menu: what it made it, or that there was none to press */
			else if (strncmp(l, "ANALOG\ton=", 10) == 0)
				fprintf(stderr, "analog: the DualShock's ANALOG button pressed; analog %s\n",
				        atoi(l + 10) ? "on" : "off");
			else if (strcmp(l, "ERROR\tcode=no_analog") == 0)
				fprintf(stderr, "analog: no DualShock to press ANALOG on\n");
			else if (strcmp(l, "ERROR\tcode=analog_busy") == 0)
				fprintf(stderr, "analog: ANALOG already being pressed\n");
			/* ChaOS: Deadcast's: the memory card is newer than the place it
			 * would have gone back to, or that place couldn't be taken */
			else if (strcmp(l, "NEWERSAVE") == 0 || strcmp(l, "NOTRESUMED") == 0) {
				if (d_on_state) d_on_state(l);
			}
			else if (strncmp(l, "ERROR", 5) && d_note_state(l)) { }
			/* Nobody has pressed anything for as long as the player asked.
			 * Handled exactly as a power press: STOP the game, and the
			 * launcher's existing after-the-game check powers the device
			 * down. No new path, and the autosave happens either way. */
			else if (strncmp(l, "IDLE", 4) == 0 && !sent_stop) {
				/* Said out loud: a shutdown from here left nothing in the
				 * log to tell it from a power press, which is how the one
				 * Diatom sent seven frames into a game went unexplained. */
				fprintf(stderr, "idle: the emulator reports nobody there, "
				                "powering off\n");
				plat_set_power_pressed(true);
				sent_stop = 1;
				stop_at = plat_now_ms();
				dsend("STOP");
			}
			else if (strncmp(l, "EXIT", 4) == 0) {
				/* A crash and a quit arrive on the SAME line, and only the
				 * reason tells them apart. This threw the line away and
				 * returned, so a game that died of SIGSEGV was logged as
				 * "exit: back in 50 ms" - identical to backing out of a
				 * game normally, and the only hint that anything was wrong
				 * came later, from the resident being gone.
				 *
				 * Diatom has always sent it: on_crash emits
				 * "EXIT reason=crash signal=SIGSEGV" from the signal
				 * handler, and Diatom's protocol makes `signal=` free to add
				 * because unknown keys are ignored. It was reported and
				 * discarded, which is worse than never having been sent - it
				 * looks like a firmware with nothing to say about the failure.
				 *
				 * Only the ones that are not a clean quit. Logging every
				 * EXIT would put a line in the log for every game anyone
				 * ever finishes, and a log that says something on every
				 * exit says nothing about the interesting ones. */
				if (strncmp(l, "EXIT\treason=user", 16) != 0)
					fprintf(stderr, "diatom: %s\n", l);
				/* ChaOS: Deadcast, ended by an error of its own: no place kept */
				if (d_other[0] && strncmp(l, "EXIT\treason=user", 16) != 0) return RES_DEAD;
				d_apply_levels();
				if (g_perf) perf_at_exit();
				return RES_EXIT;
			}
			else if (strncmp(l, "ERROR", 5) == 0) {
				fprintf(stderr, "diatom: %s\n", l);
				/* ChaOS: a SAVE, LOAD or UNDOLOAD that failed, for the
				 * chords' note and Undo Save */
				if (d_got_running) d_note_state(l);
				/* Before RUNNING it means the game never started and the
				 * display is still ours. After, it is a failed menu op the
				 * menu already showed; the game is still going.
				 *
				 * Getting this wrong is expensive, which is why the flag is
				 * no longer a local. Reported 2026-09-06: Load -> Auto asked
				 * for a state that could not exist, the ERROR arrived on a
				 * re-entry where the local had reset, and a failed menu
				 * operation was read as a dead emulator. The launcher then
				 * started a SECOND emulator while the first still held the
				 * framebuffer - two presenters, which wedges the display
				 * engine in-kernel, and the supervisor powered the device
				 * off. */
				if (!d_got_running) {
					const char *m = strstr(l, "msg=");

					snprintf(d_error, sizeof d_error, "%s", m ? m + 4 : "it didn't start");
					d_error[strcspn(d_error, "\t\r\n")] = '\0';
					return RES_DEAD;
				}
			}
		}
		if (dsock < 0) return RES_DEAD;            /* EOF mid-game */

		/* The launcher's own slice of the game session. Bounded work only -
		 * see plat_resident_on_tick. */
		if (d_on_tick) d_on_tick();
		if (d_got_running && !sent_stop && d_ask_pause && d_ask_pause()) dsend("PAUSE");

		if (device_power_pressed() && !sent_stop) {
			plat_set_power_pressed(true);
			sent_stop = 1;
			stop_at = plat_now_ms();
			dsend("STOP");
		}
		/* The battery about to run out: as the power button, so the game
		 * saves on its way out rather than the PMIC cutting it off. */
		if (!sent_stop && d_battery_empty && d_battery_empty()) {
			fprintf(stderr, "battery: empty, ending the game and powering off\n");
			plat_set_power_pressed(true);
			sent_stop = 1;
			stop_at = plat_now_ms();
			dsend("STOP");
		}
		/* A termination arriving mid-game. Without this the loop waits for a
		 * game that nobody is going to end, and the process cannot be
		 * signaled out of it - which is how `killall tortos.elf` came to do
		 * nothing at all while a game was up. STOP, then the existing
		 * escalation below applies if the core will not honor it. */
		if (plat_terminating() && !sent_stop) {
			sent_stop = 1;
			stop_at = plat_now_ms();
			dsend("STOP");
		}

		if (autostop_s > 0 && !sent_stop &&
		    plat_now_ms() - start > (unsigned)autostop_s * 1000u) {
			sent_stop = 1;
			stop_at = plat_now_ms();
			dsend("STOP");
		}

		/* STOP is a request; a core wedged inside retro_run cannot honor
		 * it. Escalate on the clock: SIGTERM still flushes saves, SIGKILL
		 * is the end of the line and reports the emulator dead. */
		if (sent_stop && stop_at) {
			unsigned waited = plat_now_ms() - stop_at;
			pid_t pid = diatom_pid();
			if (waited > d_stop_ms) {
				if (pid > 0) kill(pid, SIGKILL);
				dclose();
				return RES_DEAD;
			}
			if (waited > 2500 && pid > 0) kill(pid, SIGTERM);
		}
	}
}

/* ChaOS: the resident emulator, ended while no game is in it - a port is
 * about to have the display, the sound and the memory to itself. Nothing is
 * running in it, so SIGTERM loses nothing; respawn_resident (main.c) puts it
 * back afterwards. */
void plat_resident_end(void)
{
	DIR *d = opendir("/proc");
	struct dirent *e;

	/* ChaOS: any level it reported and wasn't applied yet, applied now, so
	 * nothing after (a port's volume keys, bt_volume_follow) reads a level of
	 * an emulator that is gone (2026-11-27) */
	d_apply_levels();
	dclose();
	if (!d) return;
	/* By its command line rather than /tmp/diatom.pid: launch.sh writes that
	 * for the one it starts, and respawn_resident's never had one */
	while ((e = readdir(d))) {
		char path[64], cmd[512];
		long v = strtol(e->d_name, NULL, 10);
		int fd, n, i;

		if (v <= 1 || v == (long)getpid()) continue;
		snprintf(path, sizeof path, "/proc/%ld/cmdline", v);
		if ((fd = open(path, O_RDONLY)) < 0) continue;
		n = (int)read(fd, cmd, sizeof cmd - 1);
		close(fd);
		if (n <= 0) continue;
		cmd[n] = '\0';
		/* argv[0] ends in /diatom, and --socket follows: the resident */
		{
			size_t l0 = strlen(cmd);
			bool resident = false;

			if (l0 < 7 || strcmp(cmd + l0 - 7, "/diatom")) continue;
			for (i = (int)l0 + 1; i < n; i += (int)strlen(cmd + i) + 1)
				if (!strcmp(cmd + i, "--socket")) resident = true;
			if (!resident) continue;
		}
		kill((pid_t)v, SIGTERM);
		for (i = 0; i < 30 && kill((pid_t)v, 0) == 0; i++) usleep(100 * 1000);
		if (kill((pid_t)v, 0) == 0) kill((pid_t)v, SIGKILL);
	}
	closedir(d);
}

int plat_resident_wait(void)
{
	int r;

	/* Here too, for a RESUME: the in-game menu took the display back, and
	 * the game is about to present again. Releasing twice is harmless. */
	device_display_release();
	r = diatom_wait();
	/* Back from Diatom, by whatever route - PAUSED and EXIT come after it has
	 * let go, and a dead emulator holds nothing. */
	device_display_take();

	/* Input ownership just came back to this process, so anything remembered
	 * about the jack was formed while something else was driving.
	 *
	 * A cable that went in or out DURING the game was seen by Diatom and not
	 * by this side, which leaves jack_was describing a world that is over. The
	 * poll then compares the hardware against that memory, finds them equal,
	 * and returns without re-mapping - so a headphone-window value stays in
	 * the register with the jack out. Measured 2026-09-05: 29, against a
	 * speaker window whose quiet end is 39, which is a working speaker at
	 * almost no volume.
	 *
	 * It is here rather than at the call site because forgetting it is not
	 * optional and a caller cannot be relied on to remember. Diatom does the
	 * same on its side, in diatom_port_level_invalidate. The device file
	 * forgets the mute switch's position here too, for the same reason. */
	device_levels_forget();
	return r;
}

/* One line on the connection that is already open, connecting for nothing.
 * For the device file, which tells a running game about the mute switch the
 * moment it moves, and has no business starting a connection to do it. */
bool plat_resident_tell(const char *fmt, ...)
{
	char line[1600];
	va_list ap;

	va_start(ap, fmt);
	vsnprintf(line, sizeof line, fmt, ap);
	va_end(ap);
	return dsend("%s", line);
}
