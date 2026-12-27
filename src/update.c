/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: updates over Wi-Fi. See update.h. */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "update.h"
#include "net.h"
#include "fits.h"

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#ifdef __linux__
#include <sys/mount.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#endif

/* ChaOS: an update's download and its unpacking at the lowest priority, for
 * the processor (nice 19) and for the card (the idle I/O class), so a game
 * started while one runs is never the one that waits. A download can go on
 * through a game - it is curl, apart from this process - and unpacking is
 * xz over 40 MB; neither should cost a frame. Best-effort: a kernel that
 * refuses either leaves the process as it was. */
static void background_priority(pid_t pid)
{
#ifdef __linux__
	setpriority(PRIO_PROCESS, (id_t)pid, 19);
#ifdef SYS_ioprio_set
	/* IOPRIO_WHO_PROCESS, IOPRIO_CLASS_IDLE << IOPRIO_CLASS_SHIFT */
	syscall(SYS_ioprio_set, 1, (int)pid, 3 << 13);
#endif
#else
	(void)pid;
#endif
}

#define OTA_URL "https://github.com/SkyWalker541/ChaOS/releases/latest/download/ChaOS-ota.txt"
/* ChaOS: the testing channel's. A test build is a prerelease of its own
 * (v2.6.0-test1), which GitHub's "latest" never names, so each one also puts
 * its ChaOS-ota.txt on the one prerelease tagged "testing" (release.yml). A
 * card on the testing channel asks both and takes the newer. */
#define OTA_TEST_URL "https://github.com/SkyWalker541/ChaOS/releases/download/testing/ChaOS-ota.txt"
#define OTA_TEST_TMP "/tmp/chaos-ota-test.txt"
#define DL_URL  "https://github.com/SkyWalker541/ChaOS/releases/download/v%s/%s"
#define OTA_TMP "/tmp/chaos-ota.txt"
#define NOTES_URL "https://github.com/SkyWalker541/ChaOS/releases/download/v%s/ChaOS-notes.txt"
#define NOTES_TMP "/tmp/chaos-notes.txt"
#define BOOT_MNT "/tmp/chaos-boot"

static char g_dev[256];          /* <card>/.dev */
static char g_dl[300];           /* the download, compressed */
static char g_dl_part[310];
static char g_root_upd[300];     /* what rootswitch looks for */
static char g_stamp[300];        /* which version that is */
static char g_repair[300];       /* there when it was downloaded as a repair */
static char g_version[32];       /* running */
static bool g_testing;           /* the testing channel (upd_set_testing) */
static bool g_asking_test;       /* the check's second question, the testing channel's */
static char g_system[24];        /* this card's ChaOS/SYSTEM, "" before 0.9.2 */
static char g_app_dir[300];      /* the small update, unpacked: ChaOS/, Licenses/ */
static char g_root_dir[256];     /* the card's ChaOS/ */
static char g_base[32];          /* this card's TortOS base */
static bool g_pro;               /* ChaOS: a Brick Pro (upd_set_pro) */
static bool g_not_here;          /* the latest can't start on this device */
static bool g_base_read;         /* g_latest.base is the release's own (checked),
                                  * not the card's put in for a waiting download */

static upd_state g_state = UPD_IDLE;
static ota_info  g_latest;
static char      g_err[120];
static pid_t     g_pid = -1;     /* the check, the download or the unpack */
static bool      g_check_failed; /* the last FAILED was the check's */
static time_t    g_auto_at;      /* the automatic check, last tried */

/* The automatic check: once Wi-Fi is up, and then again every half hour for as
 * long as the Brick is on, so a release shows up without a restart. A check
 * that could not reach GitHub is tried again sooner, in a quarter of an hour.
 * Nothing is asked while a download or an install is running. A version that
 * was already announced is not announced again. */
#define UPD_AUTO_EVERY  (30 * 60)
#define UPD_RETRY_EVERY (15 * 60)
static char      g_announced[32];
static pid_t     g_notes_pid = -1;
static char      g_notes_for[32];   /* the version they are, or are being, fetched for */
static char      g_notes[4096];
static bool      g_notes_have;
static char      g_row[48];

/* ---- parsing -------------------------------------------------------------- */

static void trim(char *s)
{
	char *e = s + strlen(s);
	while (e > s && isspace((unsigned char)e[-1])) *--e = '\0';
	memmove(s, s + strspn(s, " \t"), strlen(s + strspn(s, " \t")) + 1);
}

/* "2.5.0", and a test build's "2.7.9-test" (or, until 2.7.8-test1, "2.6.0-test1") */
static bool version_ok(const char *v)
{
	int dots = 0;
	if (!isdigit((unsigned char)*v)) return false;
	for (; *v && *v != '-'; v++) {
		if (*v == '.') dots++;
		else if (!isdigit((unsigned char)*v)) return false;
	}
	if (*v == '-') {
		if (strncmp(v, "-test", 5)) return false;
		for (v += 5; *v; v++) if (!isdigit((unsigned char)*v)) return false;
	}
	return dots >= 1 && dots <= 3;
}

bool ota_parse(const char *text, ota_info *o)
{
	const char *p = text;
	bool hex = true;
	int i;

	memset(o, 0, sizeof *o);
	while (p && *p) {
		const char *nl = strchr(p, '\n');
		size_t n = nl ? (size_t)(nl - p) : strlen(p);
		char line[256], *eq;

		if (n >= sizeof line) n = sizeof line - 1;
		memcpy(line, p, n);
		line[n] = '\0';
		p = nl ? nl + 1 : NULL;
		if (line[0] == '#' || !(eq = strchr(line, '='))) continue;
		*eq = '\0';
		trim(line);
		trim(eq + 1);
#define FIELD(name) if (!strcmp(line, #name)) snprintf(o->name, sizeof o->name, "%s", eq + 1)
		FIELD(version);
		else FIELD(base);
		else FIELD(root);
		else FIELD(sha256);
		else FIELD(notes);
		else FIELD(system);
		else FIELD(app);
		else FIELD(app_sha256);
		else if (!strcmp(line, "size")) o->size = atoll(eq + 1);
		else if (!strcmp(line, "app_size")) o->app_size = atoll(eq + 1);
#undef FIELD
	}
	for (i = 0; i < 64; i++)
		if (!isxdigit((unsigned char)o->sha256[i])) hex = false;
	/* The small one, whole or not at all */
	{
		bool ok = o->system[0] && o->app[0] && !strchr(o->app, '/') &&
		          strstr(o->app, ".tar.xz") && strlen(o->app_sha256) == 64 &&
		          o->app_size > 0;
		for (i = 0; ok && i < 64; i++)
			if (!isxdigit((unsigned char)o->app_sha256[i])) ok = false;
		if (!ok) o->system[0] = o->app[0] = o->app_sha256[0] = '\0', o->app_size = 0;
	}
	/* The root's name is a file name in the release, nothing else */
	return version_ok(o->version) && o->base[0] && o->root[0] &&
	       !strchr(o->root, '/') && strstr(o->root, ".squashfs.xz") &&
	       hex && strlen(o->sha256) == 64 && o->size > 0;
}

/* The numbers first; then a test build comes before the release it leads
 * to (2.6.0-test2 < 2.6.0), and after the test before it */
int ota_vercmp(const char *a, const char *b)
{
	while ((*a && *a != '-') || (*b && *b != '-')) {
		long x = strtol(a, (char **)&a, 10), y = strtol(b, (char **)&b, 10);
		if (x != y) return x < y ? -1 : 1;
		if (*a == '.') a++;
		if (*b == '.') b++;
	}
	if (!*a && !*b) return 0;
	if (!*a) return 1;          /* b is a test of the same: a is newer */
	if (!*b) return -1;
	{
		long x = strtol(a + strcspn(a, "0123456789"), NULL, 10);
		long y = strtol(b + strcspn(b, "0123456789"), NULL, 10);
		return x == y ? 0 : x < y ? -1 : 1;
	}
}

void upd_set_testing(bool on) { g_testing = on; }
bool upd_testing(void) { return g_testing; }

/* ---- the card's side ------------------------------------------------------ */

static bool read_small(const char *path, char *out, size_t n)
{
	FILE *f = fopen(path, "r");
	size_t got;
	if (!f) return false;
	got = fread(out, 1, n - 1, f);
	fclose(f);
	out[got] = '\0';
	return got > 0;
}

static void fail(const char *why)
{
	snprintf(g_err, sizeof g_err, "%s", why);
	g_state = UPD_FAILED;
	fprintf(stderr, "update: %s\n", why);
}

/* A folder and what is in it, by the device's own rm */
static void rm_tree(const char *dir)
{
	pid_t pid;
	struct stat st;

	if (!dir[0] || stat(dir, &st) != 0) return;
	pid = fork();
	if (pid == 0) {
		execl("/bin/rm", "rm", "-rf", dir, (char *)NULL);
		_exit(127);
	}
	if (pid > 0) waitpid(pid, NULL, 0);
}

/* The small update put in place: each of its files copied beside the card's
 * and renamed over it, launch.sh and VERSION last, so a copy cut short by the
 * power leaves the old ones saying it did not finish. A marker beside it
 * (chaos-app.installing) is there from before the first file to after the
 * last, and upd_init finishes a copy it finds cut short before anything else
 * runs. card is the games partition. 0 when it all went. */
static char g_app_mark[320];

static int app_copy(const char *card)
{
	pid_t pid;
	int st = -1;

	pid = fork();
	if (pid < 0) return -1;
	if (pid == 0) {
		execl("/bin/sh", "sh", "-c",
		      "cd \"$1\" || exit 2\n"
		      "find . -type f ! -path ./ChaOS/launch.sh ! -path ./ChaOS/VERSION | "
		      "while IFS= read -r f; do\n"
		      "  d=\"$2/${f#./}\"; mkdir -p \"${d%/*}\" || exit 3\n"
		      "  cp -p \"$f\" \"$d.chaos-new\" && mv -f \"$d.chaos-new\" \"$d\" || exit 3\n"
		      "done || exit 3\n"
		      "sync\n"
		      "for f in ChaOS/launch.sh ChaOS/VERSION; do\n"
		      "  [ -f \"$f\" ] || continue\n"
		      "  cp -p \"$f\" \"$2/$f.chaos-new\" && mv -f \"$2/$f.chaos-new\" \"$2/$f\" || exit 3\n"
		      "done\n"
		      "sync\n",
		      "install", g_app_dir, card, (char *)NULL);
		_exit(127);
	}
	waitpid(pid, &st, 0);
	return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

static char g_card[256];

/* A finished download waiting from before, or leftovers of an installed one */
static void look_on_card(void)
{
	char v[48], elf[340], *nl;
	struct stat st;

	/* The stamp: the version, then "app" for a small one or "full" */
	if (read_small(g_stamp, v, sizeof v)) {
		bool small = (nl = strchr(v, '\n')) && !strncmp(nl + 1, "app", 3);
		bool full = nl && !strncmp(nl + 1, "full", 4);   /* said so: 0.9.3 on */
		if (nl) *nl = '\0';
		trim(v);
		snprintf(elf, sizeof elf, "%s/ChaOS/tortos.elf", g_app_dir);
		/* A full install of the version running is a repair, and still
		 * waiting while its root is (rootswitch removes it once written).
		 * Only one downloaded AS a repair: an update downloaded here and
		 * then installed another way - ChaOS Installer, or a card written
		 * from the image - is the version running too, and offering it
		 * again told a tester to update to what he had just installed
		 * (2.7.3-test1 to test2, 2026-11-23). */
		bool repair = full && access(g_repair, F_OK) == 0;

		if ((small ? stat(elf, &st) : stat(g_root_upd, &st)) == 0 && version_ok(v) &&
		    (ota_vercmp(v, g_version) > 0 || (repair && ota_vercmp(v, g_version) == 0))) {
			if (fits(snprintf(g_latest.version, sizeof g_latest.version, "%s", v),
			         sizeof g_latest.version)) {
				snprintf(g_latest.base, sizeof g_latest.base, "%s", g_base);
				g_latest.small = small;
				g_state = UPD_READY;
				return;
			}
			/* Longer than any version: removed below, as one that
			 * version_ok refuses is. Never offered under a cut name. */
			g_latest.version[0] = '\0';
		}
		/* Installed (rootswitch removed the root), or older than this */
		if (ota_vercmp(v, g_version) <= 0)
			fprintf(stderr, "update: %s waiting from before, but %s is running: removed\n",
			        v, g_version);
		unlink(g_root_upd);
		unlink(g_stamp);
		unlink(g_repair);
	}
	rm_tree(g_app_dir);
	unlink(g_dl);
	unlink(g_dl_part);
}

void upd_init(const char *card, const char *root, const char *version,
              const char *base)
{
	char path[300], b[32];

	g_state = UPD_IDLE;
	memset(&g_latest, 0, sizeof g_latest);
	g_base_read = false;

	snprintf(g_dev, sizeof g_dev, "%s/.dev", card);
	snprintf(g_dl, sizeof g_dl, "%s/chaos-update.squashfs.xz", g_dev);
	snprintf(g_dl_part, sizeof g_dl_part, "%s.part", g_dl);
	snprintf(g_root_upd, sizeof g_root_upd, "%s/root-update.squashfs", g_dev);
	snprintf(g_stamp, sizeof g_stamp, "%s/chaos-update.version", g_dev);
	snprintf(g_repair, sizeof g_repair, "%s/chaos-update.repair", g_dev);
	snprintf(g_app_dir, sizeof g_app_dir, "%s/chaos-app", g_dev);
	snprintf(g_app_mark, sizeof g_app_mark, "%s/chaos-app.installing", g_dev);
	snprintf(g_card, sizeof g_card, "%s", card);
	snprintf(g_root_dir, sizeof g_root_dir, "%s", root);
	/* A small update the power cut short: finished now, before it is
	 * mistaken for installed (the new launcher may be in place already) */
	if (access(g_app_mark, F_OK) == 0) {
		char elf[340];
		snprintf(elf, sizeof elf, "%s/ChaOS/tortos.elf", g_app_dir);
		int code = access(elf, F_OK) == 0 ? app_copy(card) : 0;
		fprintf(stderr, "update: a small update cut short, finished: %d\n", code);
		if (code == 0) {
			rm_tree(g_app_dir);
			unlink(g_stamp);
			unlink(g_repair);
			unlink(g_app_mark);
			sync();
		}
	}
	snprintf(path, sizeof path, "%s/SYSTEM", root);
	if (read_small(path, g_system, sizeof g_system)) trim(g_system);
	snprintf(g_version, sizeof g_version, "%s", version);
	snprintf(path, sizeof path, "%s/BASE", root);
	if (read_small(path, b, sizeof b)) { trim(b); snprintf(g_base, sizeof g_base, "%s", b); }
	else snprintf(g_base, sizeof g_base, "%s", base);
	look_on_card();
}

upd_state upd_get(void) { return g_state; }
const ota_info *upd_latest(void) { return &g_latest; }
const char *upd_error(void) { return g_err; }
const char *upd_base(void) { return g_base; }

void upd_set_pro(bool pro) { g_pro = pro; }

bool upd_not_for_this_device(const char *version, const char *base)
{
	if (!g_pro) return false;
	if (base && *base) return !strstr(base, "+p");
	/* No base: the version alone. Every Pre-Release has carried Pro Detect
	 * since 2.7.9-test1, and Public from 2.8.11 (CHAOS_PRO_PUBLIC); a
	 * Public 2.8.10 or before would leave a white screen. */
	if (!version || !*version) return true;
	return !strstr(version, "-test") && ota_vercmp(version, CHAOS_PRO_PUBLIC) < 0;
}

bool upd_latest_not_here(void) { return g_not_here; }

long long upd_size_of(bool small)
{
	return small && g_latest.can_small ? g_latest.app_size : g_latest.size;
}

long long upd_size(void)
{
	return upd_size_of(g_latest.small);
}

bool upd_receiving(void)
{
	struct stat st;
	return g_state == UPD_DOWNLOADING && stat(g_dl_part, &st) == 0 && st.st_size > 0;
}

int upd_percent(void)
{
	struct stat st;
	if (g_state == UPD_DOWNLOADING && upd_size() > 0 && stat(g_dl_part, &st) == 0) {
		long long p = (long long)st.st_size * 100 / (upd_size() > 0 ? upd_size() : 1);
		return p > 99 ? 99 : (int)p;
	}
	return 0;
}

/* ---- the steps -------------------------------------------------------------- */

bool upd_check(void)
{
	g_err[0] = '\0';
	if (g_pid > 0) return g_state == UPD_CHECKING;
	if (g_state == UPD_READY) return true;   /* nothing to ask until it goes */
	unlink(OTA_TMP);
	unlink(OTA_TEST_TMP);
	g_asking_test = false;
	g_pid = net_get_spawn(OTA_URL, OTA_TMP, 20);
	if (g_pid <= 0) { fail("Couldn't start the check"); return false; }
	g_state = UPD_CHECKING;
	return true;
}

/* What a release read from GitHub means for this card: whether the small
 * update fits it, whether it can start here at all (a Brick Pro and a release
 * without Pro Detect), and the state that leaves. Strips what can't be
 * installed. Apart from checked() so tools/update-check.c can ask it. */
upd_state upd_judge(ota_info *o)
{
	/* The small one when this card's system is the release's: ChaOS's
	 * own files, a few megabytes, rather than the whole system */
	o->can_small = o->app[0] && g_system[0] && !strcmp(o->system, g_system);
	o->small = o->can_small;
	g_not_here = ota_vercmp(o->version, g_version) > 0 && upd_not_for_this_device(o->version, o->base);
	if (g_not_here) {
		/* Named, so Updates can say why, but nothing to download: no root,
		 * no app, so Update, Full Install and ChaOS Transfer have nothing */
		o->root[0] = o->app[0] = '\0';
		o->can_small = o->small = false;
		fprintf(stderr, "update: %s on %s doesn't carry Pro Detect: not offered to a Brick Pro\n",
		        o->version, o->base);
		return UPD_CURRENT;
	}
	if (ota_vercmp(o->version, g_version) <= 0) return UPD_CURRENT;
	if (strcmp(o->base, g_base) != 0) return UPD_INSTALLER;
	return UPD_AVAILABLE;
}

static void checked(bool ok)
{
	char text[2048];
	ota_info o;

	g_check_failed = true;
	if (!ok || !read_small(OTA_TMP, text, sizeof text)) {
		fail("Couldn't reach GitHub");
		return;
	}
	if (!ota_parse(text, &o)) { fail("Update info unreadable"); return; }
	/* The testing channel's, when it is newer: a channel with no test out
	 * yet (no file) is just the release's */
	if (g_testing) {
		char tt[2048];
		ota_info t;

		if (read_small(OTA_TEST_TMP, tt, sizeof tt) && ota_parse(tt, &t) &&
		    ota_vercmp(t.version, o.version) > 0)
			o = t;
	}
	unlink(OTA_TMP);
	unlink(OTA_TEST_TMP);
	g_check_failed = false;
	g_latest = o;
	g_base_read = true;
	g_state = upd_judge(&g_latest);
	o = g_latest;
	fprintf(stderr, "update: running %s on %s (system %s), latest %s on %s (system %s): %s\n",
	        g_version, g_base, g_system[0] ? g_system : "?", o.version, o.base,
	        o.system[0] ? o.system : "?", o.can_small ? "small or full" : "full");
}

static bool g_redone;      /* this download is the second, the first damaged */

static bool download(bool small);

bool upd_download(bool small)
{
	g_redone = false;
	return download(small);
}

static bool download(bool small)
{
	char url[400];
	struct statvfs vs;

	if (!g_latest.root[0]) return false;
	if (strcmp(g_latest.base, g_base) != 0) return false;   /* ChaOS Installer's */
	/* ChaOS: nothing a Brick Pro can't start, a Full Install of an older
	 * Public release from a Pre-Release included */
	if (upd_not_for_this_device(g_latest.version, g_base_read ? g_latest.base : NULL)) return false;
	/* A newer one either way; the one installed, only in full (a repair) */
	if (g_state == UPD_CURRENT) small = false;
	else if (g_state != UPD_AVAILABLE && !(g_state == UPD_FAILED && g_latest.version[0]))
		return false;
	g_latest.small = small && g_latest.can_small;
	g_check_failed = false;
	g_err[0] = '\0';
	mkdir(g_dev, 0755);
	/* The download, then the root it unpacks to (about 1.4 times as big),
	 * with room to spare */
	if (statvfs(g_dev, &vs) == 0 &&
	    (long long)vs.f_bavail * (long long)vs.f_frsize < upd_size() * 4 + (64LL << 20)) {
		fail("Not enough space on the card");
		return false;
	}
	unlink(g_dl_part);
	/* A repair says so, for look_on_card after a restart */
	if (g_state == UPD_CURRENT) {
		FILE *f = fopen(g_repair, "w");

		if (f) fclose(f);
	} else {
		unlink(g_repair);
	}
	snprintf(url, sizeof url, DL_URL, g_latest.version,
	         g_latest.small ? g_latest.app : g_latest.root);
	g_pid = net_get_spawn(url, g_dl_part, 1800);
	if (g_pid <= 0) { fail("Couldn't start the download"); return false; }
	background_priority(g_pid);
	g_state = UPD_DOWNLOADING;
	fprintf(stderr, "update: downloading %s\n", url);
	return true;
}

/* Checked against the release's SHA-256, unpacked (xz checks its own
 * contents), and put where rootswitch looks, all by the device's own tools in
 * one child, so the launcher keeps drawing */
static void unpack(void)
{
	pid_t pid;

	if (rename(g_dl_part, g_dl) != 0) { fail("The download went missing"); return; }
	pid = fork();
	if (pid < 0) { fail("Couldn't check the download"); return; }
	if (pid == 0) {
		/* Its own process group, so a game can stop the whole of it - the
		 * shell, sha256sum, xz and tar - and start it again (upd_hold) */
		setpgid(0, 0);
		background_priority(0);                  /* the child, and what it runs */
	}
	if (pid == 0 && g_latest.small) {
		/* The small one: unpacked beside the card's ChaOS, and only the
		 * launcher there taken as proof it is whole */
		execl("/bin/sh", "sh", "-c",
		      "h=$(sha256sum \"$1\" | cut -d' ' -f1) || exit 2\n"
		      "[ \"$h\" = \"$2\" ] || exit 3\n"
		      "rm -rf \"$3.part\" \"$3\" && mkdir -p \"$3.part\" || exit 4\n"
		      "xz -dc \"$1\" | tar -x -C \"$3.part\" || exit 4\n"
		      "[ -f \"$3.part/ChaOS/tortos.elf\" ] && [ -f \"$3.part/ChaOS/VERSION\" ] || exit 5\n"
		      "sync\n"
		      "mv \"$3.part\" \"$3\" && printf '%s\\napp\\n' \"$4\" > \"$5\" && rm -f \"$1\" && sync\n",
		      "unpack", g_dl, g_latest.app_sha256, g_app_dir, g_latest.version, g_stamp,
		      (char *)NULL);
		_exit(127);
	}
	if (pid == 0) {
		execl("/bin/sh", "sh", "-c",
		      "h=$(sha256sum \"$1\" | cut -d' ' -f1) || exit 2\n"
		      "[ \"$h\" = \"$2\" ] || exit 3\n"
		      "xz -dc \"$1\" > \"$3.part\" || exit 4\n"
		      "head -c 4 \"$3.part\" | grep -q hsqs || exit 5\n"
		      "sync\n"
		      "mv -f \"$3.part\" \"$3\" && printf '%s\\nfull\\n' \"$4\" > \"$5\" && rm -f \"$1\" && sync\n",
		      "unpack", g_dl, g_latest.sha256, g_root_upd, g_latest.version, g_stamp,
		      (char *)NULL);
		_exit(127);
	}
	g_pid = pid;
	g_state = UPD_UNPACKING;
}

static void unpacked(int code)
{
	char part[320];

	snprintf(part, sizeof part, "%s.part", g_root_upd);
	unlink(part);
	snprintf(part, sizeof part, "%s.part", g_app_dir);
	rm_tree(part);
	if (code == 0) {
		g_state = UPD_READY;
		fprintf(stderr, "update: %s checked and ready\n", g_latest.version);
		return;
	}
	unlink(g_dl);
	/* Whole, by curl's word, and yet not the release's: damaged here, on the
	 * card or in memory, as nothing gets past https changed. A second try is
	 * usually good (a tester, 2026-12-23), so it is made for them, once. */
	if (code == 3 && !g_redone) {
		const bool repair = access(g_repair, F_OK) == 0;

		g_redone = true;
		fprintf(stderr, "update: the download was damaged: again\n");
		g_state = repair ? UPD_CURRENT : UPD_AVAILABLE;
		if (!download(g_latest.small) && !g_err[0]) fail("Couldn't start the download");
		return;
	}
	/* Every message here is in the README's table (make check-update) */
	if (code == 3) fail("Checksum didn't match");
	else if (code == 4 || code == 5) fail("The download wouldn't unpack");
	else fail("Couldn't check the download");
}

/* ChaOS: nothing of an update runs while a game does (upd_hold). A
 * download is stopped, keeping what it has, and carried on from there after;
 * unpacking - the card's own work, nothing to time out - is frozen and let go
 * where it was. */
static bool g_held_dl, g_held_unpack;

void upd_hold(bool hold)
{
	if (hold) {
		if (g_pid > 0 && g_state == UPD_DOWNLOADING && !g_held_dl) {
			kill(g_pid, SIGTERM);
			waitpid(g_pid, NULL, 0);
			net_spawn_done(g_pid);
			g_pid = -1;
			g_held_dl = true;
			fprintf(stderr, "update: download held for a game\n");
		} else if (g_pid > 0 && g_state == UPD_UNPACKING && !g_held_unpack) {
			kill(-g_pid, SIGSTOP);
			g_held_unpack = true;
			fprintf(stderr, "update: unpacking held for a game\n");
		}
		return;
	}
	if (g_held_unpack) {
		g_held_unpack = false;
		if (g_pid > 0) kill(-g_pid, SIGCONT);
		fprintf(stderr, "update: unpacking goes on\n");
	}
	if (g_held_dl) {
		char url[400];

		g_held_dl = false;
		if (g_state != UPD_DOWNLOADING) return;
		snprintf(url, sizeof url, DL_URL, g_latest.version,
		         g_latest.small ? g_latest.app : g_latest.root);
		g_pid = net_get_spawn_resume(url, g_dl_part, 1800);
		if (g_pid <= 0) { fail("Couldn't start the download"); return; }
		background_priority(g_pid);
		fprintf(stderr, "update: download goes on\n");
	}
}

/* ChaOS: held for a game this process ends for (Dreamcast): nothing is left to
 * let it go on, so what is running of it ends. A frozen child would have
 * stayed for good, and one going on would have run through the game. The files
 * are left as a power off would leave them: Updates offers it again. */
void upd_let_go(void)
{
	if (g_pid > 0 && (g_state == UPD_DOWNLOADING || g_state == UPD_UNPACKING)) {
		kill(g_state == UPD_UNPACKING ? -g_pid : g_pid, SIGKILL);
		waitpid(g_pid, NULL, 0);
		net_spawn_done(g_pid);
		g_pid = -1;
	}
	if (g_held_dl || g_held_unpack) fprintf(stderr, "update: stopped for a Dreamcast game\n");
	g_held_dl = g_held_unpack = false;
}

void upd_cancel(void)
{
	if (g_held_unpack && g_pid > 0) kill(-g_pid, SIGCONT);
	g_held_dl = g_held_unpack = false;
	if (g_pid > 0 && (g_state == UPD_DOWNLOADING || g_state == UPD_UNPACKING)) {
		kill(g_state == UPD_UNPACKING ? -g_pid : g_pid, SIGTERM);
		waitpid(g_pid, NULL, 0);
		net_spawn_done(g_pid);
		g_pid = -1;
	}
	if (g_state == UPD_DOWNLOADING || g_state == UPD_UNPACKING) {
		char part[320];
		snprintf(part, sizeof part, "%s.part", g_root_upd);
		unlink(g_dl_part);
		unlink(g_dl);
		unlink(part);
		snprintf(part, sizeof part, "%s.part", g_app_dir);
		rm_tree(part);
		g_state = UPD_AVAILABLE;
	}
}

bool upd_remove(void)
{
	if (g_state != UPD_READY) return false;
	unlink(g_root_upd);
	rm_tree(g_app_dir);
	unlink(g_stamp);
	unlink(g_repair);
	g_state = g_latest.root[0] ? UPD_AVAILABLE : UPD_IDLE;
	return true;
}

const char *upd_notes(void)
{
	return g_notes_have && !strcmp(g_notes_for, g_latest.version) ? g_notes : NULL;
}

/* The notes, alongside: one small GET for the version found, and again
 * after a failure only when asked again by a later tick */
static bool notes_tick(bool online)
{
	int st;

	if (g_notes_pid > 0) {
		if (waitpid(g_notes_pid, &st, WNOHANG) != g_notes_pid) return false;
		net_spawn_done(g_notes_pid);
		g_notes_pid = -1;
		if (WIFEXITED(st) && WEXITSTATUS(st) == 0 &&
		    read_small(NOTES_TMP, g_notes, sizeof g_notes)) {
			trim(g_notes);
			g_notes_have = g_notes[0] != '\0';
		}
		unlink(NOTES_TMP);
		return g_notes_have;
	}
	if (online && g_latest.version[0] && ota_vercmp(g_latest.version, g_version) > 0 &&
	    strcmp(g_notes_for, g_latest.version) != 0) {
		char url[200];

		snprintf(g_notes_for, sizeof g_notes_for, "%s", g_latest.version);
		g_notes_have = false;
		snprintf(url, sizeof url, NOTES_URL, g_latest.version);
		g_notes_pid = net_get_spawn(url, NOTES_TMP, 20);
	}
	return false;
}

bool upd_tick(bool online)
{
	upd_state was = g_state;
	bool notes = notes_tick(online);
	int st;

	/* The automatic check, from the shelf and the menus: the launcher's loop
	 * does not run while a game does, so a game is never interrupted */
	{
		bool settled = g_state == UPD_IDLE || g_state == UPD_CURRENT ||
		               g_state == UPD_AVAILABLE || g_state == UPD_INSTALLER ||
		               (g_state == UPD_FAILED && g_check_failed);
		int every = g_check_failed ? UPD_RETRY_EVERY : UPD_AUTO_EVERY;

		if (online && g_pid <= 0 && settled && time(NULL) - g_auto_at >= every) {
			g_auto_at = time(NULL);
			upd_check();
		}
	}
	if (g_pid > 0 && waitpid(g_pid, &st, WNOHANG) == g_pid) {
		int code = WIFEXITED(st) ? WEXITSTATUS(st) : -1;
		pid_t done = g_pid;

		g_pid = -1;
		switch (g_state) {
		case UPD_CHECKING:
			net_spawn_done(done);
			/* The release's, then (testing) the testing channel's: its
			 * failing only leaves the release's */
			if (code == 0 && g_testing && !g_asking_test) {
				g_asking_test = true;
				g_pid = net_get_spawn(OTA_TEST_URL, OTA_TEST_TMP, 20);
				if (g_pid > 0) break;
			}
			if (g_asking_test) code = 0;
			g_asking_test = false;
			checked(code == 0);
			break;
		case UPD_DOWNLOADING:
			net_spawn_done(done);
			if (code == 0) unpack();
			else { unlink(g_dl_part); fail("The download stopped"); }
			break;
		case UPD_UNPACKING:
			unpacked(code);
			break;
		default:
			break;
		}
	}
	return g_state != was || notes;
}

bool upd_check_failed(void) { return g_state == UPD_FAILED && g_check_failed; }

void upd_offline(bool radio_off)
{
	if (g_pid > 0) return;
	g_check_failed = !g_latest.version[0];
	if (radio_off) fail("Wi-Fi is off");
	else fail("Wi-Fi isn't connected");
}

/* ---- arming the boot ------------------------------------------------------ */

/* /dev/<name> of the GPT partition called `label` */
static bool partition(const char *label, char *dev, size_t n, long long *bytes)
{
	DIR *d = opendir("/sys/class/block");
	struct dirent *e;
	bool found = false;

	if (!d) return false;
	while (!found && (e = readdir(d))) {
		char path[300], line[128], want[80];
		FILE *f;

		snprintf(path, sizeof path, "/sys/class/block/%s/uevent", e->d_name);
		if (!(f = fopen(path, "r"))) continue;
		snprintf(want, sizeof want, "PARTNAME=%s\n", label);
		while (fgets(line, sizeof line, f))
			if (!strcmp(line, want)) { found = true; break; }
		fclose(f);
		if (found) {
			/* a device name cut short is some other device: not found,
			 * and nothing is written to it */
			if (!fits(snprintf(dev, n, "/dev/%s", e->d_name), n)) {
				dev[0] = '\0';
				found = false;
				break;
			}
			if (bytes) {
				snprintf(path, sizeof path, "/sys/class/block/%s/size", e->d_name);
				*bytes = read_small(path, line, sizeof line) ? atoll(line) * 512 : 0;
			}
		}
	}
	closedir(d);
	return found;
}

bool upd_arm(void)
{
#ifdef __linux__
	char boot[64], root[64], scr[16384], marker[64];
	unsigned char magic[4] = { 0 };
	long long room = 0;
	struct stat st;
	FILE *f;
	int fd;
	bool knows;

	if (g_state != UPD_READY) return false;
	g_err[0] = '\0';
	/* ChaOS: never on a Brick Pro without Pro Detect. A download fetched
	 * this session has the release's base; one waiting from before (a Pro
	 * that fetched a Public release on 2.8.7-test or earlier) only its
	 * version, the card's base standing in for the rest (look_on_card) */
	if (upd_not_for_this_device(g_latest.version, g_base_read ? g_latest.base : NULL)) {
		fprintf(stderr, "update: %s waiting doesn't carry Pro Detect: not installed on a Brick Pro\n",
		        g_latest.version);
		snprintf(g_err, sizeof g_err, "It can't start a Brick Pro");
		return false;
	}
	/* The small one goes in now, while the launcher waits: a few megabytes
	 * of files, then the restart starts the new ones */
	if (g_latest.small) {
		int fd = open(g_app_mark, O_WRONLY | O_CREAT | O_TRUNC, 0644), code;
		if (fd < 0) {
			fail("Couldn't write to the card");
			g_state = UPD_READY;
			return false;
		}
		fsync(fd);
		close(fd);
		code = app_copy(g_card);
		if (code != 0) {
			/* The marker stays: the next start finishes it */
			fail("Couldn't copy the update");
			g_state = UPD_READY;
			return false;
		}
		rm_tree(g_app_dir);
		unlink(g_stamp);
		unlink(g_repair);
		unlink(g_app_mark);
		sync();
		fprintf(stderr, "update: %s's files in place\n", g_latest.version);
		return true;
	}
	if (stat(g_root_upd, &st) != 0 || !(f = fopen(g_root_upd, "rb"))) {
		fail("The download is gone");
		unlink(g_stamp);
		unlink(g_repair);
		g_state = UPD_FAILED;
		return false;
	}
	if (fread(magic, 1, 4, f) != 4) magic[0] = 0;
	fclose(f);
	if (memcmp(magic, "hsqs", 4) != 0) {
		fail("The download isn't a system");
		g_state = UPD_READY;   /* Remove Download is the way out */
		return false;
	}
	if (!partition("plastron-root", root, sizeof root, &room) || st.st_size > room) {
		fail("Too big for this card");
		g_state = UPD_READY;   /* still on the card, to try again */
		return false;
	}
	if (!partition("boot", boot, sizeof boot, NULL)) {
		fail("No boot partition found");
		g_state = UPD_READY;   /* still on the card, to try again */
		return false;
	}
	mkdir(BOOT_MNT, 0755);
	if (mount(boot, BOOT_MNT, "vfat", 0, NULL) != 0) {
		fail("Couldn't open the boot files");
		g_state = UPD_READY;   /* still on the card, to try again */
		return false;
	}
	/* This boot must be one that installs a waiting root: TortOS 2.1.1's
	 * does, and any card that cannot is told to use the installer rather
	 * than left with a file it will never act on */
	/* The whole script: 2.8.17's is 5 KB, its root-update past 4 KB (the
	 * separate review, 2026-12-17); zeroed, as a script holds NULs */
	memset(scr, 0, sizeof scr);
	knows = read_small(BOOT_MNT "/boot.scr", scr, sizeof scr) &&
	        memmem(scr, sizeof scr - 1, "root-update", 11);
	if (knows) {
		snprintf(marker, sizeof marker, "%s/root-update", BOOT_MNT);
		fd = open(marker, O_WRONLY | O_CREAT | O_TRUNC, 0644);
		if (fd < 0 || write(fd, "1\n", 2) != 2 || fsync(fd) != 0) knows = false;
		if (fd >= 0) close(fd);
	}
	sync();
	umount(BOOT_MNT);
	if (!knows) {
		fail("Needs ChaOS Installer");
		g_state = UPD_READY;   /* still on the card, to try again */
		return false;
	}
	/* Full: the card's ChaOS/VERSION goes, so init.d/tortos copies every one
	 * of ChaOS's files fresh from the new system at that boot, the version
	 * already installed too. Its seed only adds and replaces ChaOS's own
	 * files: where the shelf was, what was playing, and everything outside
	 * ChaOS/ - games, saves, settings - stay. */
	{
		char vf[300];
		snprintf(vf, sizeof vf, "%s/VERSION", g_root_dir);
		unlink(vf);
		sync();
	}
	fprintf(stderr, "update: %s armed for the next boot\n", g_latest.version);
	return true;
#else
	fail("No boot partition found");   /* a computer has none of the Brick's */
	return false;
#endif
}

void upd_demo(upd_state s, const char *version, const char *error)
{
	snprintf(g_latest.version, sizeof g_latest.version, "%s", version);
	snprintf(g_latest.base, sizeof g_latest.base, "%s", g_base);
	snprintf(g_latest.root, sizeof g_latest.root, "ChaOS-v%s-brick-root.squashfs.xz", version);
	g_latest.size = 38213248;
	g_latest.app_size = 5663336;
	g_latest.can_small = g_latest.small = true;
	snprintf(g_err, sizeof g_err, "%s", error ? error : "");
	g_state = s;
	g_not_here = false;
	g_base_read = false;
}

/* For --updates 2xx: the newest release is one a Brick Pro can't take */
void upd_demo_not_here(void)
{
	g_latest.root[0] = '\0';
	g_latest.can_small = g_latest.small = false;
	g_not_here = true;
}

/* ---- what the shelf and the menu say ------------------------------------- */

bool upd_announce(char *out, int outn)
{
	if ((g_state != UPD_AVAILABLE && g_state != UPD_INSTALLER) ||
	    !strcmp(g_announced, g_latest.version))
		return false;
	snprintf(g_announced, sizeof g_announced, "%s", g_latest.version);
	snprintf(out, outn, "ChaOS %s is available: MENU > Updates", g_latest.version);
	return true;
}

const char *upd_row_value(void)
{
	switch (g_state) {
	case UPD_AVAILABLE:
	case UPD_INSTALLER:
		snprintf(g_row, sizeof g_row, "%s available", g_latest.version);
		return g_row;
	case UPD_DOWNLOADING:
		if (!upd_receiving()) return "connecting";
		snprintf(g_row, sizeof g_row, "downloading %d%%", upd_percent());
		return g_row;
	case UPD_UNPACKING:
		return "checking";
	case UPD_READY:
		snprintf(g_row, sizeof g_row, "%s ready", g_latest.version);
		return g_row;
	default:
		return NULL;
	}
}

