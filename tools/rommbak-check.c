/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: what RomM's sync replaces, kept first (src/rommbak.h).
 *
 * The file calls are wrapped (the linker's --wrap), so each in turn can be
 * the last before a power cut, or fail as a bad or full card makes it: after
 * any of them the player's save is whole, under its name or in the backups. */
#include "rommbak.h"
#include "fits.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static int bad, good, g_call, g_at = -1, g_err;   /* g_err 0: the power goes */
#define CK(x, ...) do { if (x) good++; else { bad++; printf("  FAIL line %d: ", __LINE__); printf(__VA_ARGS__); puts(""); } } while (0)

static bool trip(void)
{
	if (g_at < 0 || g_call++ != g_at) return false;
	if (!g_err) _exit(42);
	errno = g_err;
	return true;
}
int __real_rename(const char *a, const char *b);
int __wrap_rename(const char *a, const char *b) { return trip() ? -1 : __real_rename(a, b); }
int __real_unlink(const char *a);
int __wrap_unlink(const char *a) { return trip() ? -1 : __real_unlink(a); }
int __real_fsync(int fd);
int __wrap_fsync(int fd) { return trip() ? -1 : __real_fsync(fd); }
ssize_t __real_read(int fd, void *b, size_t n);
ssize_t __wrap_read(int fd, void *b, size_t n) { return trip() ? -1 : __real_read(fd, b, n); }
ssize_t __real_write(int fd, const void *b, size_t n);
ssize_t __wrap_write(int fd, const void *b, size_t n)
{
	if (g_at >= 0 && g_call == g_at && n > 1) { if (__real_write(fd, b, n / 2) < 0) {} }   /* half of it got there */
	return trip() ? -1 : __real_write(fd, b, n);
}

static char base[] = "/tmp/rommbakXXXXXX", S[200], B[200], P[300];
static char mine[70000], theirs[90000];

static void put(const char *p, const char *d, size_t n)
{
	FILE *f = fopen(p, "wb");

	if (!f || fwrite(d, 1, n, f) != n || fclose(f)) { printf("can't write %s\n", p); exit(2); }
}
static bool is(const char *p, const char *d, size_t n)
{
	static char b[100000];
	FILE *f = fopen(p, "rb");
	size_t k;

	if (!f) return false;
	k = fread(b, 1, sizeof b, f);
	fclose(f);
	return k == n && !memcmp(b, d, n);
}
/* how many backups, and whether one is `d` whole */
static int kept(const char *d, size_t n, bool *whole)
{
	DIR *x = opendir(B);
	struct dirent *e;
	char p[600];
	int k = 0;

	*whole = false;
	while (x && (e = readdir(x))) {
		if (e->d_name[0] == '.' || !strcmp(e->d_name, "States")) continue;
		snprintf(p, sizeof p, "%s/%s", B, e->d_name);
		k++;
		if (is(p, d, n)) *whole = true;
	}
	if (x) closedir(x);
	return k;
}
static void stage(bool here)
{
	char c[300];

	snprintf(c, sizeof c, "rm -rf '%s'/*", base);
	if (system(c) != 0) exit(2);
	mkdir(S, 0755);
	if (!rbk_ready(S)) { puts("no backup folder"); exit(2); }
	if (here) put(P, mine, sizeof mine);
}
static int g_fail, g_asked, g_meddle;
static bool get(void *ctx, const char *to)
{
	int at = g_at;

	(void)ctx;
	g_asked++;
	if (g_fail-- > 0) return false;
	g_at = -1;             /* the download is another program's */
	put(to, theirs, sizeof theirs);
	if (g_meddle) put(P, "SYNCED", 6);
	g_at = at;
	return true;
}
static rbk_result go(void) { g_asked = 0; return rbk_replace(B, P, "Game", ".srm", 1765000000, sizeof theirs, get, NULL); }

static void names(void)
{
	char a[700], b[700], head[300], *s;
	int i, pre;

	stage(false);
	CK(rbk_name(B, "Zelda (USA)", ".srm", 1765000000, a, sizeof a) && !strcmp(strrchr(a, '/'), "/Zelda (USA).1765000000.srm"), "as it always was: %s", a);
	put(a, "x", 1);
	CK(rbk_name(B, "Zelda (USA)", ".srm", 1765000000, b, sizeof b) && strcmp(a, b), "never one already there: %s", b);
	/* the last that fits whole, and the first that doesn't */
	memset(head, 'L', sizeof head); head[255 - 15] = '\0';
	CK(rbk_name(B, head, ".srm", 1765000000, a, sizeof a) && strlen(strrchr(a, '/') + 1) == 255 && !strchr(a, '~'), "255 bytes, whole");
	head[255 - 15] = 'L'; head[255 - 14] = '\0';
	CK(rbk_name(B, head, ".srm", 1765000000, a, sizeof a) && strlen(strrchr(a, '/') + 1) == 255 && strchr(a, '~') && strstr(a, ".1765000000.srm"), "cut, the date and ending kept");
	put(a, "x", 1);
	head[255 - 15] = 'M';
	CK(rbk_name(B, head, ".srm", 1765000000, b, sizeof b) && strcmp(a, b) && !strstr(b, "-2"), "two that differ only at the end are two names");
	/* three-byte letters, at each place the cut can fall */
	for (pre = 0; pre < 3; pre++) {
		memset(head, 'a', (size_t)pre); head[pre] = '\0';
		for (i = 0; i < 83 && strlen(head) + 3 <= 251; i++) strcat(head, "\xe3\x83\x86");
		CK(rbk_name(B, head, ".server", 1765000000, a, sizeof a) && strlen(strrchr(a, '/') + 1) <= 255, "Japanese, %d before", pre);
		for (s = strrchr(a, '/') + 1 + pre; (unsigned char)*s == 0xe3; s += 3)
			if ((unsigned char)s[1] != 0x83 || (unsigned char)s[2] != 0x86) break;
		CK(*s == '~', "cut between letters, %d before", pre);
		put(a, "x", 1);
	}
}

static void sweep(bool here)
{
	static const int errs[] = { 0, EIO, ENOSPC };
	unsigned e;

	for (e = 0; e < 3; e++) {
		int at, st;

		for (at = 0; at < 400; at++) {
			bool whole, now_mine, now_theirs;
			pid_t pid;
			int n;

			stage(here);
			fflush(stdout);
			if (!(pid = fork())) { g_at = at; g_err = errs[e]; g_call = 0; st = (int)go(); _exit(g_call <= at ? 99 : st); }
			waitpid(pid, &st, 0);
			n = kept(mine, sizeof mine, &whole);
			now_mine = is(P, mine, sizeof mine);
			now_theirs = is(P, theirs, sizeof theirs);
			if (here) {
				CK(now_mine || now_theirs, "call %d (%d): the save is one or the other, whole", at, errs[e]);
				CK(now_mine || whole, "call %d (%d): mine is never lost", at, errs[e]);
			} else CK(now_theirs || access(P, F_OK) != 0, "call %d (%d): whole or not there", at, errs[e]);
			if (errs[e] && WIFEXITED(st) && WEXITSTATUS(st) != 99)
				CK((WEXITSTATUS(st) == RBK_OK) == now_theirs, "call %d (%d): what it says is so (%d)", at, errs[e], WEXITSTATUS(st));
			/* and the next sync does it */
			g_fail = 0;
			CK(go() == RBK_OK && is(P, theirs, sizeof theirs) && (!here || (kept(mine, sizeof mine, &whole) >= n && whole)), "call %d (%d): and again", at, errs[e]);
			if (WIFEXITED(st) && WEXITSTATUS(st) == 99) break;
		}
		CK(at >= (here ? 10 : 4) && at < 400, "every call was tried: %d", at);
	}
}

int main(void)
{
	bool whole;
	struct stat a, b;
	char p[700];
	size_t i;

	for (i = 0; i < sizeof mine; i++) mine[i] = (char)(i * 7 + (i >> 8));
	for (i = 0; i < sizeof theirs; i++) theirs[i] = (char)(i * 5 + (i >> 9) + 1);
	if (!mkdtemp(base)) return 2;
	snprintf(S, sizeof S, "%s/Saves", base);
	if (!fits(snprintf(B, sizeof B, "%s/.romm-backup", S), sizeof B) || !fits(snprintf(P, sizeof P, "%s/Game.srm", S), sizeof P)) return 2;
	/* the folder: from nothing, and again */
	mkdir(S, 0755);
	snprintf(p, sizeof p, "%s/States", B);
	CK(rbk_ready(S) && access(p, F_OK) == 0 && rbk_ready(S), "both folders made, from nothing");
	names();
	stage(true); stat(P, &a);
	CK(go() == RBK_OK && kept(mine, sizeof mine, &whole) == 1 && whole && is(P, theirs, sizeof theirs), "kept and replaced");
	snprintf(p, sizeof p, "%s/Game.1765000000.srm", B);
	CK(stat(p, &b) == 0 && a.st_mtime == b.st_mtime, "the backup has the save's date");
	CK(go() == RBK_OK && kept(mine, sizeof mine, &whole) == 1, "the same one again makes no backup");
	stage(true); g_fail = 1; CK(go() == RBK_OK && g_asked == 2, "a connection that dropped once");
	stage(true); g_fail = 2; CK(go() == RBK_NET && g_asked == 2 && is(P, mine, sizeof mine) && kept(mine, sizeof mine, &whole) == 0, "twice: nothing changed, no backup left over");
	g_fail = 0;
	stage(true); g_asked = 0;
	CK(rbk_replace(B, P, "Game", ".srm", 1, 1L << 60, get, NULL) == RBK_FULL && !g_asked && is(P, mine, sizeof mine), "no room: said, and nothing fetched");
	CK(rbk_keep_server(B, P, "Game", ".server", 1, 7, 1L << 60, get, NULL) == RBK_FULL, "nor for the server's");
	stage(true); g_meddle = 1;
	CK(go() == RBK_CHANGED && is(P, "SYNCED", 6), "one that came meanwhile is left"); g_meddle = 0;
	stage(false); g_meddle = 1;
	CK(go() == RBK_CHANGED && is(P, "SYNCED", 6), "also where there was none"); g_meddle = 0;
	stage(false);
	CK(rbk_keep_server(B, P, "Game.gb.1.state", ".server", 5, 7, 0, get, NULL) == RBK_OK && kept(theirs, sizeof theirs, &whole) == 1 && whole, "the server's kept");
	g_asked = 0;
	CK(rbk_keep_server(B, P, "Game.gb.1.state", ".server", 5, 7, sizeof theirs, get, NULL) == RBK_OK && kept(theirs, sizeof theirs, &whole) == 1, "kept once, however often it is asked");
	stage(true); rbk_ready(S); g_fail = 99; go(); g_asked = 0;
	CK(rbk_replace(B, P, "Game", ".srm", 1, 0, get, NULL) == RBK_NET && g_asked == 1, "a server that failed twice gets one try from then on");
	g_fail = 0; rbk_ready(S);
	sweep(true);
	sweep(false);
	/* the server's, the same: OK only with the backup whole */
	{
		int at, st, e;
		pid_t pid;

		for (e = 0; e < 2; e++) for (at = 0; at < 60; at++) {
			stage(true);
			fflush(stdout);
			if (!(pid = fork())) {
				g_at = at; g_err = e ? EIO : 0; g_call = 0;
				_exit((int)rbk_keep_server(B, P, "Game", ".server", 5, 7, sizeof theirs, get, NULL));
			}
			waitpid(pid, &st, 0);
			if (kept(theirs, sizeof theirs, &whole)) CK(whole, "server's, call %d: whole or not there", at);
			else CK(WEXITSTATUS(st) != RBK_OK, "server's, call %d: never said kept and not", at);
			CK(is(P, mine, sizeof mine), "server's, call %d: mine untouched", at);
		}
	}
	{
		char c[300];

		snprintf(c, sizeof c, "rm -rf '%s'", base);
		if (system(c) != 0) return 2;
	}
	if (bad) { printf("rommbak: %d of %d failed\n", bad, bad + good); return 1; }
	printf("ok: what RomM's sync replaces is kept (%d checks, every file call cut and failed)\n", good);
	return 0;
}
