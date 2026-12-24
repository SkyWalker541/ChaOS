/* SPDX-License-Identifier: GPL-3.0-or-later */
/* WiFi over the stock wpa_supplicant. See wifi.h for the position: none of
 * this is TortOS's own networking, it is a client of firmware that already
 * works.
 *
 * Everything runs through posix_spawn or fork and execv rather than popen, and that is not
 * fastidiousness. An SSID is 32 arbitrary octets chosen by whoever owns the
 * access point, it arrives here from the air, and this process is root. A
 * network named `"; rm -rf / #` handed to a shell is a remote command
 * execution from anyone standing near the device. execv passes arguments as
 * a vector and never parses them, which removes the whole class rather than
 * escaping around it -- and it fixes the ordinary bugs too, since SSIDs with
 * spaces and quotes in them are common and legal.
 *
 * The passphrase still reaches wpa_cli as an argument, so it is briefly
 * visible in /proc/<pid>/cmdline. Closing that means speaking the control
 * protocol over its unix socket directly instead of shelling out at all.
 * Worth doing if this device ever runs anything untrusted; today the only
 * processes on it are the launcher, the emulator and plastron's own services,
 * and anything that could read that cmdline is already root.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "wifi.h"
#include "wificonf.h"

/* ChaOS: on every build (wifi.h) */
int wifi_flags_kind(const char *f)
{
	if (!f) return 0;
	if (strstr(f, "-PSK") || strstr(f, "+PSK") || strstr(f, "SAE")) return 1;
	if (strstr(f, "WPA") || strstr(f, "WEP") || strstr(f, "RSN") || strstr(f, "OSEN")) return 2;
	return 0;
}

/* ChaOS: a password WPA can take, on every build (wifi.h) */
bool wifi_psk_ok(const char *psk)
{
	size_t n = psk ? strlen(psk) : 0, h = 0;

	while (h < n && strchr("0123456789abcdefABCDEF", psk[h])) h++;
	return (n >= 8 && n <= 63) || (n == 64 && h == 64);
}

/* ChaOS: the scan's settling rule, on every build (wifi.h) */
int wifi_scan_networks(const char *results)
{
	const char *line = results;
	int n = 0;

	while (line && *line) {
		const char *end = strchr(line, '\n');
		size_t len = end ? (size_t)(end - line) : strlen(line);

		if (len > 0 && strncmp(line, "bssid", 5) != 0) n++;
		line = end ? end + 1 : NULL;
	}
	return n;
}

int wifi_scan_settle(wifi_settle *s, int networks)
{
	if (++s->ticks >= 9) return 1;                          /* cap */
	if (networks > 0 && networks == s->last) {
		if (++s->stable >= 2) return 1;
	} else {
		s->stable = 0;
		s->last = networks;
	}
	return 0;
}

#ifdef __linux__

#include <fcntl.h>
#include <poll.h>
#include <spawn.h>
#include <sys/file.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

#ifndef WPA_CLI                     /* a stand-in, for tools/radio-check.c */
#define WPA_CLI  "/usr/sbin/wpa_cli"
#endif
#define WPA_SOCK "/var/run/wpa_supplicant"   /* wpa_supplicant's own default */
#define WLAN     "wlan0"

/* ChaOS: set on radio.c's thread only: once it is true, what that thread is
 * waiting for is ended, so nothing of it outlives the launcher (radio_stop) */
static _Thread_local const _Atomic bool *g_quit;
void wifi_quit_flag(const _Atomic bool *quit) { g_quit = quit; }

/* Run a command, capture stdout, return its exit status (-1 if it could not
 * be run at all). `out` is always NUL-terminated.
 *
 * ChaOS: never longer than RUN_LIMIT_S, as bt.c's run: it waited for ever,
 * so a wpa_supplicant start or stop that hung (a driver that won't unload)
 * held the launcher's menus with it, the off switch without a word on
 * screen (the separate review, 2026-12-10). A command killed so answers -2.
 * The longest one here is the supplicant's start, a few seconds. */
#define RUN_LIMIT_S 30

/* Seconds that never jump: the clock is set over Wi-Fi, as it joins */
static time_t mono_s(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec;
}

static int run(char *const argv[], char *out, size_t cap)
{
	posix_spawn_file_actions_t fa;
	int fd[2], status = -1, i;
	pid_t pid;
	size_t used = 0;
	time_t until;
	bool killed = false, reaped = false;

	if (out && cap) out[0] = '\0';
	/* ChaOS: close-on-exec, or a program started on another thread meanwhile
	 * holds the pipe open and this waits for that one's end; and posix_spawn,
	 * which doesn't copy the launcher's page tables: a fork of it stopped the
	 * drawing thread too, each time an open menu asked (radio.h) */
	if (pipe2(fd, O_CLOEXEC) < 0) return -1;
	if (posix_spawn_file_actions_init(&fa) != 0) { close(fd[0]); close(fd[1]); return -1; }
	posix_spawn_file_actions_adddup2(&fa, fd[1], STDOUT_FILENO);
	posix_spawn_file_actions_adddup2(&fa, fd[1], STDERR_FILENO);
	i = posix_spawn(&pid, argv[0], &fa, NULL, argv, environ);
	posix_spawn_file_actions_destroy(&fa);
	close(fd[1]);
	if (i != 0) { close(fd[0]); return -1; }
	until = mono_s() + RUN_LIMIT_S;
	for (;;) {
		struct pollfd pfd = { fd[0], POLLIN, 0 };
		ssize_t n;
		char scratch[256];
		char *dst = (out && used + 1 < cap) ? out + used : scratch;
		size_t room = (out && used + 1 < cap) ? cap - used - 1 : sizeof scratch;

		if (!reaped && mono_s() >= until) { kill(pid, SIGKILL); killed = true; break; }
		if (!reaped && g_quit && *g_quit) { kill(pid, SIGKILL); killed = true; break; }
		if (poll(&pfd, 1, reaped ? 0 : g_quit ? 50 : 200) <= 0) {
			/* ended, and nothing left to read: a copy of the pipe held
			 * by some other child is not worth waiting for. Looked at
			 * once more after it is known to have ended: what it wrote
			 * just before was lost otherwise (the separate review) */
			if (reaped) break;
			if (waitpid(pid, &status, WNOHANG) == pid) reaped = true;
			continue;
		}
		n = read(fd[0], dst, room);
		if (n <= 0) break;
		if (dst != scratch) used += (size_t)n;
	}
	if (out && cap) out[used] = '\0';
	close(fd[0]);
	if (!reaped && waitpid(pid, &status, 0) < 0) return -1;
	if (killed) return -2;
	return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

/* wpa_cli with the socket and interface always supplied, because forgetting
 * either makes it talk to a default path that does not exist here and fail in
 * a way that looks like "no wifi" rather than "wrong arguments". */
static int wpa(char *out, size_t cap, const char *a, const char *b,
               const char *c, const char *d)
{
	char *argv[10];
	int n = 0;

	argv[n++] = (char *)WPA_CLI;
	argv[n++] = (char *)"-p";
	argv[n++] = (char *)WPA_SOCK;
	argv[n++] = (char *)"-i";
	argv[n++] = (char *)WLAN;
	if (a) argv[n++] = (char *)a;
	if (b) argv[n++] = (char *)b;
	if (c) argv[n++] = (char *)c;
	if (d) argv[n++] = (char *)d;
	argv[n] = NULL;
	return run(argv, out, cap);
}

static bool wpa_ok(const char *a, const char *b, const char *c, const char *d)
{
	char out[128];
	return wpa(out, sizeof out, a, b, c, d) == 0 && strncmp(out, "OK", 2) == 0;
}

/* One value out of `key=value` output. */
static bool kv(const char *text, const char *key, char *out, int cap)
{
	size_t klen = strlen(key);
	const char *p = text;

	while (p && *p) {
		if (!strncmp(p, key, klen) && p[klen] == '=') {
			const char *v = p + klen + 1;
			const char *e = strchr(v, '\n');
			int n = e ? (int)(e - v) : (int)strlen(v);
			if (n >= cap) n = cap - 1;
			memcpy(out, v, (size_t)n);
			out[n] = '\0';
			return true;
		}
		p = strchr(p, '\n');
		if (p) p++;
	}
	return false;
}

/* ChaOS: the locks the boot's wifi_on takes too (sd/brick/launch.sh): the
 * radio's start, waited for (it takes seconds, and this waits for the radio
 * anyway), and the DHCP client's, only tried (the boot holds it while its
 * udhcpc asks for a lease, up to 35 s: it is starting one). The screen
 * opened during the boot's start could start the supplicant twice, or a
 * second udhcpc (the audit, 2026-12-10). */
#define WIFI_UP_LOCK "/tmp/chaos-wifi-up.lock"
#define DHCP_LOCK    "/tmp/chaos-dhcp.lock"

static int lock_take(const char *path, bool wait)
{
	int fd = open(path, O_RDWR | O_CREAT | O_CLOEXEC, 0600);

	if (fd < 0) return -1;
	if (flock(fd, wait ? LOCK_EX : LOCK_EX | LOCK_NB) != 0) { close(fd); return -1; }
	return fd;
}

static void lock_give(int fd) { if (fd >= 0) close(fd); }

/* ChaOS: the supplicant's saved networks, where /etc/init.d/wpa_supplicant
 * keeps them: by the same rule, so the two always name one file */
static const char *conf_path(void)
{
	static char p[512];
	const char *u = getenv("USERDATA_PATH");

	snprintf(p, sizeof p, "%s/wifi/wpa_supplicant.conf",
	         u && *u ? u : "/mnt/SDCARD/.userdata/brick");
	return p;
}

/* ChaOS: the saved networks mended, for the boot's wifi_on (launch.sh runs
 * `tortos.elf --wifi-mend` before it starts the supplicant, when a saved
 * line holds a quote and a "#"): it started the supplicant on a file an
 * older ChaOS had saved unreadable, and Wi-Fi stayed off (the review) */
int wifi_mend(void)
{
	int n = wificonf_repair(conf_path());

	if (n > 0) fprintf(stderr, "wifi: %d saved line(s) rewritten so the supplicant reads them\n", n);
	return n;
}

/* ChaOS: saved, then mended where wpa_supplicant wrote a line it can't read
 * back (wificonf.h): a name or password with a quote and a "#" after it left
 * a file that kept Wi-Fi off for every network from the next start */
static void save_config(void)
{
	char out[128];
	int n;

	wpa(out, sizeof out, "save_config", NULL, NULL, NULL);
	n = wificonf_repair(conf_path());
	if (n > 0) fprintf(stderr, "wifi: %d saved line(s) rewritten so the supplicant reads them\n", n);
}

bool wifi_up(void)
{
	char out[128];
	int i, lk;

	if (wpa(out, sizeof out, "ping", NULL, NULL, NULL) == 0 &&
	    strstr(out, "PONG")) return true;

	/* Under the lock, and asked again there: the boot's wifi_on may have
	 * started it while this waited */
	lk = lock_take(WIFI_UP_LOCK, true);
	if (!(wpa(out, sizeof out, "ping", NULL, NULL, NULL) == 0 && strstr(out, "PONG"))) {
		char *argv[] = { (char *)"/etc/init.d/wpa_supplicant",
		                 (char *)"start", NULL };
		/* ChaOS: a file an older ChaOS saved unreadable is mended first,
		 * or the supplicant refuses it and doesn't start */
		int n = wificonf_repair(conf_path());

		if (n > 0) fprintf(stderr, "wifi: %d saved line(s) rewritten so the supplicant reads them\n", n);
		run(argv, NULL, 0);
	}
	lock_give(lk);
	/* The stock start_service retries `ifconfig wlan0 up` five times with
	 * usleep 500000 between, so the socket is not there the instant this
	 * returns. Wait for the socket rather than for a guessed duration. */
	for (i = 0; i < 20; i++) {
		sleep(1);
		if (wpa(out, sizeof out, "ping", NULL, NULL, NULL) == 0 &&
		    strstr(out, "PONG")) return true;
	}
	return false;
}

void wifi_down(void)
{
	char *argv[] = { (char *)"/etc/init.d/wpa_supplicant",
	                 (char *)"stop", NULL };
	run(argv, NULL, 0);
}

/* Saved networks, so the list can say which ones are already known. */
/* ChaOS: an SSID as wpa_cli prints it, back to its own bytes, in place.
 *
 * wpa_cli escapes what isn't printable ASCII (its printf_encode): "Luke's"
 * with a curly apostrophe arrives as "Luke\xe2\x80\x99s", a quote as \",
 * a backslash as \\. Used as it came, that text was both what the menu showed
 * and the name ChaOS asked to join - a network by that literal name, which
 * nobody has - so a network with an accent, an emoji or a curly quote in its
 * name could never be joined, whatever the password. Decoded here wherever an
 * SSID is read; given back to wpa_supplicant as hex (wifi_connect), which
 * takes any 32 bytes as they are. */
static void unescape_ssid(char *s)
{
	char *r = s, *w = s;

	while (*r) {
		if (*r != '\\' || !r[1]) { *w++ = *r++; continue; }
		r++;
		switch (*r) {
		case 'x': {
			int v = 0, k;
			for (k = 1; k <= 2; k++) {
				char c = r[k];
				int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10
				      : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
				if (d < 0) break;
				v = v * 16 + d;
			}
			if (k == 3) { *w++ = (char)v; r += 3; }
			else { *w++ = '\\'; *w++ = *r++; }
			break;
		}
		case 'n': *w++ = '\n'; r++; break;
		case 'r': *w++ = '\r'; r++; break;
		case 't': *w++ = '\t'; r++; break;
		case 'e': *w++ = '\033'; r++; break;
		default:  *w++ = *r++; break;      /* \\ and \" */
		}
	}
	*w = '\0';
}

static int known_ssids(char list[][WIFI_SSID_MAX], int max)
{
	char out[4096];
	char *line, *save;
	int n = 0;

	if (wpa(out, sizeof out, "list_networks", NULL, NULL, NULL) != 0) return 0;
	for (line = strtok_r(out, "\n", &save); line;
	     line = strtok_r(NULL, "\n", &save)) {
		char *tab = strchr(line, '\t');
		char *end;
		if (!tab) continue;                       /* the header has no tabs */
		if (!strncmp(line, "network id", 10)) continue;
		end = strchr(++tab, '\t');
		if (end) *end = '\0';
		unescape_ssid(tab);
		if (n < max) snprintf(list[n++], WIFI_SSID_MAX, "%s", tab);
	}
	return n;
}

/* Parse a scan_results block. Split out so the blocking and non-blocking
 * entry points share one parser rather than drifting apart. Destroys `buf`. */
static int parse_results(char *buf, wifi_net *out, int max)
{
	char known[WIFI_MAX_NETS][WIFI_SSID_MAX];
	char *line, *save;
	int n = 0, nknown, i;

	nknown = known_ssids(known, WIFI_MAX_NETS);

	for (line = strtok_r(buf, "\n", &save); line;
	     line = strtok_r(NULL, "\n", &save)) {
		char *f[5], *p = line;
		int col = 0, sig;
		wifi_net e;

		if (!strncmp(line, "bssid", 5)) continue; /* header */
		/* bssid \t freq \t signal \t flags \t ssid, and the ssid is last
		 * because it may itself contain anything except a tab. */
		while (col < 5) {
			f[col++] = p;
			p = strchr(p, '\t');
			if (!p) break;
			*p++ = '\0';
		}
		if (col < 5) continue;                    /* hidden: no ssid column */
		if (!f[4][0]) continue;
		unescape_ssid(f[4]);

		memset(&e, 0, sizeof e);
		snprintf(e.ssid, sizeof e.ssid, "%s", f[4]);
		sig = atoi(f[2]);
		e.signal = sig;
		/* ChaOS: Enterprise, WEP and OWE told apart from a password's kinds */
		e.secured = wifi_flags_kind(f[3]) != 0;
		e.unsupported = wifi_flags_kind(f[3]) == 2;
		for (i = 0; i < nknown; i++)
			if (!strcmp(known[i], e.ssid)) { e.known = true; break; }

		/* One row per SSID. An access point with two radios answers twice and
		 * a mesh answers once per node; showing the same name three times
		 * would be a list of hardware, not a list of networks. Strongest
		 * wins, because that is the one it will actually associate with. */
		for (i = 0; i < n; i++)
			if (!strcmp(out[i].ssid, e.ssid)) break;
		if (i < n) {
			if (e.signal > out[i].signal) out[i].signal = e.signal;
			continue;
		}
		if (n < max) { out[n++] = e; continue; }
		/* ChaOS: full, the weakest gives way to a stronger one: kept in the
		 * order scan_results gave, an apartment block's first 24 could leave
		 * out the player's own network (the separate review, 2026-12-10) */
		/* a saved network is never the one to give way to a stranger, and
		 * gives way first to another saved one (the separate review) */
		{
			int w = -1, k;

			for (k = 0; k < n; k++) {
				if (out[k].known && !e.known) continue;
				if (w < 0 || (out[w].known && !out[k].known) ||
				    (out[w].known == out[k].known && out[k].signal < out[w].signal)) w = k;
			}
			if (w >= 0 && ((!out[w].known && e.known) || e.signal > out[w].signal)) out[w] = e;
		}
	}

	/* Strongest first. n is at most WIFI_MAX_NETS, so an insertion sort is
	 * the right amount of machinery. */
	for (i = 1; i < n; i++) {
		wifi_net t = out[i];
		int j = i - 1;
		while (j >= 0 && out[j].signal < t.signal) { out[j + 1] = out[j]; j--; }
		out[j + 1] = t;
	}
	return n;
}

/* The networks the supplicant already holds, with no scan and no radio time.
 * Instant, so a screen has something to show while a scan runs. Signal is 0 and
 * meaningless until the scan lands - a saved network is not necessarily in
 * range, and this deliberately does not pretend to know. */
int wifi_known(wifi_net *out, int max)
{
	char list[WIFI_MAX_NETS][WIFI_SSID_MAX];
	int n, i, k = 0;

	n = known_ssids(list, WIFI_MAX_NETS);
	for (i = 0; i < n && k < max; i++) {
		memset(&out[k], 0, sizeof out[k]);
		/* Bounded read, not just a bounded write. known_ssids terminates
		 * every row, but the compiler cannot see that and assumes the copy
		 * could run the whole 24 x 33 array. */
		snprintf(out[k].ssid, sizeof out[k].ssid, "%.*s",
		         (int)(WIFI_SSID_MAX - 1), list[i]);
		out[k].known = true;
		out[k].secured = true;    /* a saved network needed a key, or did not */
		k++;
	}
	return k;
}

/* A scan that does not block the caller.
 *
 * The settling rule is the same one wifi_scan has always used and it is not
 * negotiable: results fill in over several seconds and the WEAK entries arrive
 * last. Measured 2026-08-29, a flat 3-second wait returned one network where
 * the radio could see two, and the one it dropped was the weaker of the pair -
 * exactly the network somebody is squinting at the list for. Two identical
 * counts in a row means it has finished; a cap stops a radio that never settles
 * from scanning forever.
 *
 * What changed is only WHO waits. This holds the same state across calls and
 * does at most one scan_results per second, so a screen can poll it from the
 * frame it is already drawing instead of standing still for nine.
 *
 * ChaOS: the count is of networks, never scan_results' heading, and none
 * heard is never "settled" before the cap (wifi.h, wifi_scan_settle). The
 * "scan" asked for is checked: "FAIL-BUSY" is a scan already running (the
 * supplicant's own, just switched on), whose results serve as well; anything
 * else but "OK" is asked again at the next look. (The supplicant also says
 * FAIL-BUSY while it is joining, with no scan running; the looks then read
 * what it last heard, and the cap ends them, as before.) */
static char g_scan[8192];
static wifi_settle g_settle;
static int  g_scan_nets;
static bool g_scanning, g_scan_asked;
static time_t g_scan_next;

/* Ask for a scan; true once one is running, ours or the supplicant's */
static bool scan_ask(void)
{
	char buf[128];

	if (wpa(buf, sizeof buf, "scan", NULL, NULL, NULL) != 0) return false;
	return !strncmp(buf, "OK", 2) || !strncmp(buf, "FAIL-BUSY", 9);
}

bool wifi_scan_start(void)
{
	char buf[512];

	if (wpa(buf, sizeof buf, "ping", NULL, NULL, NULL) != 0 ||
	    !strstr(buf, "PONG")) return false;
	g_scan_asked = scan_ask();
	g_scan[0] = '\0';
	g_scan_nets = 0;
	memset(&g_settle, 0, sizeof g_settle);
	g_settle.last = -1;
	g_scan_next = mono_s() + 1;
	g_scanning = true;
	return true;
}

/* 0 while running, 1 when results are ready to take, -1 if no scan is running.
 * Safe to call every frame: it does nothing until its next second is due. */
int wifi_scan_poll(void)
{
	if (!g_scanning) return -1;
	if (mono_s() < g_scan_next) return 0;
	g_scan_next = mono_s() + 1;

	if (!g_scan_asked) g_scan_asked = scan_ask();
	/* a read that fails keeps what the last one heard, so a failure on the
	 * cap's look doesn't throw the scan away (the separate review) */
	{
		static char got[sizeof g_scan];

		if (wpa(got, sizeof got, "scan_results", NULL, NULL, NULL) == 0)
			memcpy(g_scan, got, sizeof g_scan);
	}
	g_scan_nets = wifi_scan_networks(g_scan);
	if (wifi_scan_settle(&g_settle, g_scan_nets)) { g_scanning = false; return 1; }
	return 0;
}

int wifi_parse_results(char *text, wifi_net *out, int max)
{
	return parse_results(text, out, max);
}

int wifi_scan_take(wifi_net *out, int max)
{
	if (g_scan_nets <= 0) return 0;           /* radio up, nothing heard */
	return parse_results(g_scan, out, max);
}

/* The blocking form, kept for the --wifi diagnostic where standing still is
 * exactly what is wanted. Built on the same three calls so there is one scan
 * implementation rather than two that can disagree. */
int wifi_scan(wifi_net *out, int max)
{
	if (!wifi_scan_start()) return -1;
	while (wifi_scan_poll() == 0) sleep(1);
	return wifi_scan_take(out, max);
}

/* Ask for a lease. The vendor's own invocation, from /etc/wifi/udhcpc_wlan0.
 *
 * Lifted out of wifi_connect because associating is not the only way to end up
 * associated: wpa_supplicant rejoins a saved network by itself the moment it
 * starts, and nothing was fetching an address for that.
 *
 * Fire and forget, NOT run(). run() waits, and this can take `-t 5 -T 7` -
 * thirty-five seconds - before -b gives up and backgrounds itself. wifi_status
 * is polled from the menu, so waiting there would stall the shelf for half a
 * minute on a network that is simply slow to answer. Double-forked so the
 * child is reparented to init and there is no zombie to reap, because nothing
 * here is going to come back and wait for it. */
static bool g_dhcp_asked;   /* a lease has been requested for this join */

#define DHCP_PID "/var/run/udhcpc.wlan0.pid"

/* The client already running for wlan0, from its PID file, or 0. */
static pid_t dhcp_running(void)
{
	char buf[16] = "";
	int fd = open(DHCP_PID, O_RDONLY);
	pid_t pid;

	if (fd < 0) return 0;
	if (read(fd, buf, sizeof buf - 1) < 0) buf[0] = '\0';
	close(fd);
	pid = (pid_t)atoi(buf);
	return pid > 0 && kill(pid, 0) == 0 ? pid : 0;
}

static void dhcp_start(void)
{
	pid_t pid;
	int lk;

	/* No -q: the client stays, and renews the lease before it runs out. With
	 * -q it took one address and left, so a session longer than the router's
	 * lease kept an address the router could hand to someone else. Staying
	 * means a second call finds it running: a new join gets a new lease by
	 * asking that one to renew now (SIGUSR1) rather than starting another.
	 * /etc/init.d/wpa_supplicant stops it with the radio. */
	pid = dhcp_running();
	if (pid) { kill(pid, SIGUSR1); return; }
	/* Held: the boot's wifi_on is starting one (its lock, above) */
	lk = lock_take(DHCP_LOCK, false);
	if (lk < 0) return;
	if (dhcp_running()) { lock_give(lk); return; }

	pid = fork();
	if (pid < 0) { lock_give(lk); return; }
	if (pid == 0) {
		if (fork() == 0) {
			char *argv[] = { (char *)"/sbin/udhcpc", (char *)"-i", (char *)WLAN,
			                 (char *)"-S", (char *)"-t", (char *)"5",
			                 (char *)"-T", (char *)"7", (char *)"-b",
			                 (char *)"-p", (char *)DHCP_PID, NULL };
			int null = open("/dev/null", O_RDWR);

			if (null >= 0) { dup2(null, 1); dup2(null, 2); }
			execv(argv[0], argv);
			_exit(127);
		}
		_exit(0);
	}
	waitpid(pid, NULL, 0);          /* the middle one, which exits at once */
	/* Held until udhcpc has written its pid file (at its start), so the
	 * boot's wifi_on, under the same lock, finds it running: at most 1 s */
	{
		int i;

		for (i = 0; i < 20 && !dhcp_running(); i++) usleep(50 * 1000);
	}
	lock_give(lk);
}

wifi_state wifi_status(char *ssid, int ssid_cap, char *ip, int ip_cap)
{
	char out[2048], state[64];

	if (ssid && ssid_cap) ssid[0] = '\0';
	if (ip && ip_cap) ip[0] = '\0';

	if (wpa(out, sizeof out, "status", NULL, NULL, NULL) != 0) return WIFI_OFF;
	if (!kv(out, "wpa_state", state, sizeof state)) return WIFI_OFF;

	if (ssid && ssid_cap) {
		kv(out, "ssid", ssid, ssid_cap);
		unescape_ssid(ssid);
	}
	if (ip && ip_cap) kv(out, "ip_address", ip, ip_cap);

	/* COMPLETED is associated, which is not the same as usable.
	 *
	 * wpa_supplicant rejoins a saved network on its own at startup, so the
	 * state reaches COMPLETED with no lease, no route and no udhcpc ever
	 * having run - and reporting that as CONNECTED put the SSID in the menu
	 * and lit up every row that needs the network. Over The Hare then opened
	 * and said "Wi-Fi went away", which is the one thing that had not
	 * happened. An association with no address is still connecting.
	 *
	 * And it will stay that way unless something asks: the only udhcpc call
	 * used to be inside wifi_connect, the path taken by choosing an SSID by
	 * hand. Asking here is what makes an auto-rejoin finish by itself. */
	if (!strcmp(state, "COMPLETED")) {
		char addr[64];

		if (kv(out, "ip_address", addr, sizeof addr) && addr[0]) {
			__atomic_store_n(&g_dhcp_asked, false, __ATOMIC_SEQ_CST);  /* armed again for the next association */
			return WIFI_CONNECTED;
		}
		/* Once per association, not once per poll: this is called from
		 * menu_build, and a udhcpc per frame would be a fork bomb wearing a
		 * status query's clothes. */
		/* exchanged: two threads can be here (radio.h, and a join) */
		if (!__atomic_exchange_n(&g_dhcp_asked, true, __ATOMIC_SEQ_CST)) dhcp_start();
		return WIFI_CONNECTING;
	}
	__atomic_store_n(&g_dhcp_asked, false, __ATOMIC_SEQ_CST);              /* not associated: arm for the next one */
	if (!strcmp(state, "SCANNING") || !strcmp(state, "DISCONNECTED") ||
	    !strcmp(state, "INACTIVE"))   return WIFI_IDLE;
	return WIFI_CONNECTING;
}

/* The id wpa_supplicant already has for this SSID, or -1. */
static int saved_id(const char *ssid, char *out_id, size_t cap)
{
	char out[4096];
	char *line, *save;

	if (wpa(out, sizeof out, "list_networks", NULL, NULL, NULL) != 0) return -1;
	for (line = strtok_r(out, "\n", &save); line;
	     line = strtok_r(NULL, "\n", &save)) {
		char *tab = strchr(line, '\t'), *end;
		if (!tab || !strncmp(line, "network id", 10)) continue;
		*tab = '\0';
		end = strchr(++tab, '\t');
		if (end) *end = '\0';
		unescape_ssid(tab);
		if (strcmp(tab, ssid)) continue;
		snprintf(out_id, cap, "%.15s", line);
		return 0;
	}
	return -1;
}

bool wifi_connect(const char *ssid, const char *psk)
{
	char out[256], id[16], hexssid[WIFI_SSID_MAX * 2 + 1], qpsk[80];
	bool reused = false;
	int i;

	if (!ssid || !*ssid) return false;
	if (!wifi_up()) return false;

	/* An already-saved network is joined by its id. Creating a second entry
	 * for it and handing that entry no passphrase produced a key_mgmt=NONE
	 * config - an OPEN network - pointed at a WPA2 access point, which cannot
	 * associate. That is what "connect to a saved network" did until
	 * 2026-08-29, and it failed every time. */
	if (psk && *psk) {
		/* A new passphrase for a known SSID replaces the old entry rather
		 * than sitting beside it, or the stale one competes to associate. */
		if (saved_id(ssid, id, sizeof id) == 0)
			wpa(out, sizeof out, "remove_network", id, NULL, NULL);
	} else if (saved_id(ssid, id, sizeof id) == 0) {
		reused = true;
	}

	if (!reused && wpa(out, sizeof out, "add_network", NULL, NULL, NULL) != 0)
		return false;
	if (!reused)
	{	/* the id is the last line, and there may be a status line above it */
		char *nl = strrchr(out, '\n');
		char *v = out;
		while (nl && (nl == out || nl[1] == '\0')) { *nl = '\0'; nl = strrchr(out, '\n'); }
		if (nl) v = nl + 1;
		snprintf(id, sizeof id, "%.15s", v);
	}
	if (!id[0] || id[0] < '0' || id[0] > '9') return false;

	/* wpa_supplicant wants the value quoted INSIDE the argument: the quotes
	 * are part of the config syntax, not shell quoting, and execv would never
	 * have stripped them anyway. */
	if (!reused) {
		/* ChaOS: the SSID as hex, unquoted: wpa_supplicant's form for any
		 * bytes at all, so a name with an accent, an emoji or a quote in it
		 * is the network's own name and not an escaped spelling of it */
		size_t k;
		for (k = 0; ssid[k] && k < WIFI_SSID_MAX - 1; k++)
			snprintf(hexssid + k * 2, 3, "%02x", (unsigned char)ssid[k]);
		hexssid[k * 2] = '\0';
		if (!wpa_ok("set_network", id, "ssid", hexssid)) goto fail;

		if (psk && *psk) {
			/* ChaOS: the password as wpa_supplicant is to take it, quoted,
			 * or as its key (wificonf_psk_arg) */
			bool key = wificonf_psk_arg(ssid, psk, qpsk, sizeof qpsk);

			if (!wpa_ok("set_network", id, "psk", qpsk)) goto fail;
			/* ChaOS: WPA3 too. Only WPA-PSK was ever asked for, so a router
			 * set to WPA3 alone - newer mesh systems, some ISPs' - never let
			 * the Brick on, the password right or not. The same password
			 * serves both; WPA2 routers are joined as before, and Protected
			 * Management Frames (which WPA3 requires) are used where offered.
			 * Not with a key: WPA3 needs the password itself, and
			 * wpa_supplicant won't save a WPA3 network that has only a key,
			 * so a network joined with one was forgotten at the next start
			 * (2026-12-16) */
			if (key || !wpa_ok("set_network", id, "key_mgmt", "WPA-PSK SAE"))
				wpa_ok("set_network", id, "key_mgmt", "WPA-PSK");
			wpa_ok("set_network", id, "ieee80211w", "1");
		} else {
			/* Genuinely open, and only because the scan said so. */
			if (!wpa_ok("set_network", id, "key_mgmt", "NONE")) goto fail;
		}
	}

	if (!wpa_ok("enable_network", id, NULL, NULL)) goto fail;
	if (!wpa_ok("select_network", id, NULL, NULL)) goto fail;

	/* Association is not instant and a wrong passphrase looks exactly like a
	 * slow one until the supplicant gives up, so this waits rather than
	 * reporting a success the moment the command was accepted. */
	for (i = 0; i < 20; i++) {
		sleep(1);
		if (wifi_status(NULL, 0, NULL, 0) == WIFI_CONNECTED) break;
	}
	if (wifi_status(NULL, 0, NULL, 0) != WIFI_CONNECTED) goto fail;

	/* Only now is the credential worth keeping. Saving before association
	 * would fill the config with passwords that never worked. */
	save_config();

	dhcp_start();
	return true;

fail:
	/* select_network disables every OTHER network, so a failed attempt used
	 * to leave the whole saved list switched off - one bad try and the device
	 * never rejoined anything again, silently, with wpa_state sitting at
	 * INACTIVE and the saved entry marked [DISABLED]. Put them back. */
	if (!reused) wpa(out, sizeof out, "remove_network", id, NULL, NULL);
	wpa(out, sizeof out, "enable_network", "all", NULL, NULL);
	return false;
}

bool wifi_forget(const char *ssid)
{
	char out[4096];
	char *line, *save;
	bool hit = false;

	if (wpa(out, sizeof out, "list_networks", NULL, NULL, NULL) != 0) return false;
	for (line = strtok_r(out, "\n", &save); line;
	     line = strtok_r(NULL, "\n", &save)) {
		char *tab = strchr(line, '\t');
		char *end, id[16];
		if (!tab || !strncmp(line, "network id", 10)) continue;
		*tab = '\0';
		snprintf(id, sizeof id, "%.15s", line);
		end = strchr(++tab, '\t');
		if (end) *end = '\0';
		unescape_ssid(tab);
		if (strcmp(tab, ssid)) continue;
		if (wpa_ok("remove_network", id, NULL, NULL)) hit = true;
	}
	if (hit) save_config();
	return hit;
}

#else  /* host build: no radio, and the shelf still has to run */

bool wifi_up(void) { return false; }
void wifi_down(void) { }
int wifi_scan(wifi_net *out, int max) { (void)out; (void)max; return -1; }
int wifi_known(wifi_net *out, int max) { (void)out; (void)max; return 0; }
bool wifi_scan_start(void) { return false; }
int wifi_scan_poll(void) { return -1; }
int wifi_scan_take(wifi_net *out, int max) { (void)out; (void)max; return 0; }
int wifi_parse_results(char *text, wifi_net *out, int max) { (void)text; (void)out; (void)max; return 0; }
bool wifi_connect(const char *ssid, const char *psk)
{
	(void)ssid; (void)psk; return false;
}
wifi_state wifi_status(char *ssid, int ssid_cap, char *ip, int ip_cap)
{
	if (ssid && ssid_cap) ssid[0] = '\0';
	if (ip && ip_cap) ip[0] = '\0';
	return WIFI_OFF;
}
bool wifi_forget(const char *ssid) { (void)ssid; return false; }
int wifi_mend(void) { return 0; }

#endif
