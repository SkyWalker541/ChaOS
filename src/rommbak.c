/* SPDX-License-Identifier: GPL-3.0-or-later */
/* See rommbak.h. */
#include "rommbak.h"
#include "fits.h"

#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>

#define PATH_N 2048
#define NAME_LONGEST 255                /* bytes; exFAT's and Linux's */
#define SPARE (1024 * 1024)             /* left free on the card */
/* A short name of its own for what is on its way, by the game's:
 * "<name>.romm.part" didn't fit for a long name, which then never synced */
#define COMING ".romm-get-"
/* A first try that took longer than this wasn't a dropped connection */
#define QUICK_S 20

static bool g_once;      /* this sync has seen the server fail twice: no more second tries */

static uint32_t code_of(const char *s)      /* FNV-1a */
{
	uint32_t h = 2166136261u;

	for (; *s; s++) h = (h ^ (unsigned char)*s) * 16777619u;
	return h;
}

static bool is_dir(const char *p)
{
	struct stat st;

	return stat(p, &st) == 0 && S_ISDIR(st.st_mode);
}

bool rbk_ready(const char *saves)
{
	char p[PATH_N];

	g_once = false;
	if (!fits(snprintf(p, sizeof p, "%s/.romm-backup", saves), sizeof p)) return false;
	mkdir(p, 0755);
	if (!is_dir(p) || !fits(snprintf(p, sizeof p, "%s/.romm-backup/States", saves), sizeof p)) return false;
	mkdir(p, 0755);
	return is_dir(p);
}

/* The i-th name there could be */
static bool name_at(const char *dir, const char *head, const char *tail, time_t when, int i, char *out, size_t n)
{
	size_t len = strlen(head), keep = len;
	char end[64], code[16] = "";

	if (strlen(tail) > 32) return false;
	if (i == 1) snprintf(end, sizeof end, ".%lld%s", (long long)when, tail);
	else        snprintf(end, sizeof end, ".%lld-%d%s", (long long)when, i, tail);
	if (len + strlen(end) > NAME_LONGEST) {
		snprintf(code, sizeof code, "~%08x", (unsigned)code_of(head));
		keep = NAME_LONGEST - strlen(end) - strlen(code);
		/* not inside a UTF-8 letter: back to where one starts */
		while (keep && ((unsigned char)head[keep] & 0xc0) == 0x80) keep--;
	}
	return fits(snprintf(out, n, "%s/%.*s%s%s", dir, (int)keep, head, code, end), n);
}

bool rbk_name(const char *dir, const char *head, const char *tail, time_t when, char *out, size_t n)
{
	struct stat st;
	int i;

	for (i = 1; i < 100; i++) {
		if (!name_at(dir, head, tail, when, i, out, n)) return false;
		if (lstat(out, &st) != 0) return errno == ENOENT;
	}
	return false;
}

/* On the card, not only in memory */
static bool synced(const char *p)
{
	int fd = open(p, O_RDONLY | O_CLOEXEC);
	bool ok = fd >= 0 && fsync(fd) == 0;

	if (fd >= 0) close(fd);
	return ok;
}

static size_t fill(int fd, char *b, size_t n, bool *err)
{
	size_t k = 0;

	while (k < n) {
		ssize_t r = read(fd, b + k, n - k);

		if (r < 0 && errno == EINTR) continue;
		if (r < 0) *err = true;
		if (r <= 0) break;
		k += (size_t)r;
	}
	return k;
}

static bool same(const char *a, const char *b)
{
	int x = open(a, O_RDONLY | O_CLOEXEC), y = open(b, O_RDONLY | O_CLOEXEC);
	static char p[32768], q[32768];
	bool ok = x >= 0 && y >= 0, err = false;

	/* what the card has, not what was just written to memory */
	if (x >= 0) (void)posix_fadvise(x, 0, 0, POSIX_FADV_DONTNEED);
	if (y >= 0) (void)posix_fadvise(y, 0, 0, POSIX_FADV_DONTNEED);
	while (ok) {
		size_t n = fill(x, p, sizeof p, &err), m = fill(y, q, sizeof q, &err);

		if (err || n != m || memcmp(p, q, n)) ok = false;
		else if (n < sizeof p) break;
	}
	if (x >= 0) close(x);
	if (y >= 0) close(y);
	return ok;
}

/* A new file the same as `from`, with its date, on the card and read back */
static rbk_result copy(const char *from, const char *to, const struct stat *st)
{
	static char b[32768];
	int x = open(from, O_RDONLY | O_CLOEXEC), y;
	struct timespec ts[2] = { st->st_mtim, st->st_mtim };
	rbk_result r = RBK_OK;
	bool err = false;

	if (x < 0) return RBK_CARD;
	if ((y = open(to, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0644)) < 0) {
		r = errno == ENOSPC ? RBK_FULL : RBK_CARD;
		close(x);
		return r;
	}
	while (r == RBK_OK) {
		size_t n = fill(x, b, sizeof b, &err), k = 0;

		if (err) r = RBK_CARD;
		while (r == RBK_OK && k < n) {
			ssize_t w = write(y, b + k, n - k);

			if (w < 0 && errno == EINTR) continue;
			if (w <= 0) r = errno == ENOSPC ? RBK_FULL : RBK_CARD;
			else k += (size_t)w;
		}
		if (n < sizeof b) break;
	}
	(void)futimens(y, ts);
	if (fsync(y) != 0 && r == RBK_OK) r = errno == ENOSPC ? RBK_FULL : RBK_CARD;
	if (close(y) != 0 && r == RBK_OK) r = RBK_CARD;
	close(x);
	if (r == RBK_OK && !same(from, to)) r = RBK_CARD;
	if (r != RBK_OK) unlink(to);
	return r;
}

/* Two files to come, of these sizes, and something left over. A card that
 * doesn't say isn't full: the writing finds out. */
static bool room(const char *dir, long long a, long long b)
{
	struct statvfs v;

	if (statvfs(dir, &v) != 0) return true;
	return (unsigned long long)v.f_bavail * v.f_frsize >= (unsigned long long)(a > 0 ? a : 0) + (b > 0 ? b : 0) + SPARE;
}

/* A web page where a save should be: a proxy's sign-in, say */
static bool is_page(const char *p)
{
	int fd = open(p, O_RDONLY | O_CLOEXEC);
	bool err = false;
	char b[16] = "";

	if (fd < 0) return false;
	fill(fd, b, sizeof b - 1, &err);
	close(fd);
	return !strncasecmp(b, "<!doctype html", 14) || !strncasecmp(b, "<html", 5);
}

/* The server's file into dir's COMING, with another go for a connection that
 * dropped. Empty is no save. */
static rbk_result fetch(const char *dir, const char *head, char *at, size_t n, rbk_fetch get, void *ctx)
{
	struct timespec a, b;
	struct stat st;
	int go, no = 0;

	if (!fits(snprintf(at, n, "%s/" COMING "%08x", dir, (unsigned)code_of(head)), n)) return RBK_CARD;
	clock_gettime(CLOCK_MONOTONIC, &a);
	for (go = 0; go < 2; go++) {
		clock_gettime(CLOCK_MONOTONIC, &b);
		if (go && (g_once || b.tv_sec - a.tv_sec > QUICK_S)) break;
		unlink(at);
		if (!get(ctx, at)) { no++; continue; }
		if (stat(at, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size <= 0 || is_page(at)) continue;
		if (synced(at)) return RBK_OK;
		unlink(at);
		return RBK_CARD;
	}
	unlink(at);
	if (no) g_once = true;
	return room(dir, 0, 0) ? RBK_NET : RBK_FULL;
}

static void settle(const char *dir)
{
	int fd = open(dir, O_RDONLY | O_DIRECTORY | O_CLOEXEC);

	if (fd < 0) return;
	(void)fsync(fd);
	close(fd);
}

rbk_result rbk_replace(const char *bdir, const char *path, const char *head, const char *tail,
                       time_t when, long size, rbk_fetch get, void *ctx)
{
	char dir[PATH_N], tmp[PATH_N], bk[PATH_N];
	struct stat st, now;
	const char *slash = strrchr(path, '/');
	rbk_result r;
	bool here;

	if (!slash || !fits(snprintf(dir, sizeof dir, "%.*s", (int)(slash - path), path), sizeof dir)) return RBK_CARD;
	here = lstat(path, &st) == 0;
	if (!here && errno != ENOENT) return RBK_CARD;
	if (here && !S_ISREG(st.st_mode)) return RBK_CARD;
	/* before anything is fetched: with nowhere to keep it, nothing comes */
	if (here && st.st_size > 0 && !is_dir(bdir)) return RBK_CARD;
	if (!room(dir, here ? st.st_size : 0, size)) return RBK_FULL;
	if ((r = fetch(dir, head, tmp, sizeof tmp, get, ctx)) != RBK_OK) return r;
	if (here && st.st_size > 0) {
		if (same(tmp, path)) { unlink(tmp); return RBK_OK; }       /* the same one */
		if (!rbk_name(bdir, head, tail, when, bk, sizeof bk)) r = RBK_CARD;
		else r = copy(path, bk, &st);
		if (r != RBK_OK) { unlink(tmp); return r; }
		settle(bdir);
	}
	/* still the one that was kept, or still none */
	if (here ? (lstat(path, &now) != 0 || now.st_size != st.st_size || now.st_mtim.tv_sec != st.st_mtim.tv_sec ||
	            now.st_mtim.tv_nsec != st.st_mtim.tv_nsec)
	         : (lstat(path, &now) == 0 || errno != ENOENT)) {
		unlink(tmp);
		return RBK_CHANGED;
	}
	if (rename(tmp, path) != 0) { unlink(tmp); return RBK_CARD; }
	settle(dir);
	return RBK_OK;
}

rbk_result rbk_keep(const char *bdir, const char *path, const char *head, const char *tail)
{
	char bk[PATH_N];
	struct stat st, had;
	rbk_result r;

	if (!is_dir(bdir) || lstat(path, &st) != 0 || !S_ISREG(st.st_mode)) return RBK_CARD;
	if (name_at(bdir, head, tail, st.st_mtime, 1, bk, sizeof bk) && lstat(bk, &had) == 0 &&
	    had.st_size == st.st_size && same(path, bk)) return RBK_OK;
	if (!room(bdir, st.st_size, 0)) return RBK_FULL;
	if (!rbk_name(bdir, head, tail, st.st_mtime, bk, sizeof bk)) return RBK_CARD;
	if ((r = copy(path, bk, &st)) == RBK_OK) settle(bdir);
	return r;
}

rbk_result rbk_keep_server(const char *bdir, const char *mine, const char *head, const char *tail,
                           time_t when, int id, long size, rbk_fetch get, void *ctx)
{
	char tmp[PATH_N], bk[PATH_N], had[PATH_N], end[32];
	struct stat st;
	rbk_result r;

	if (!is_dir(bdir)) return RBK_CARD;
	if (!fits(snprintf(end, sizeof end, "-%d%s", id, tail), sizeof end) ||
	    !name_at(bdir, head, end, when, 1, had, sizeof had)) return RBK_CARD;
	if (!room(bdir, size, 0)) return RBK_FULL;
	if ((r = fetch(bdir, head, tmp, sizeof tmp, get, ctx)) != RBK_OK) return r;
	if (same(tmp, mine)) { unlink(tmp); return RBK_SAME; }
	if (lstat(had, &st) == 0 && same(tmp, had)) { unlink(tmp); return RBK_OK; }   /* kept already */
	if (!rbk_name(bdir, head, end, when, bk, sizeof bk) || rename(tmp, bk) != 0) { unlink(tmp); return RBK_CARD; }
	settle(bdir);
	return RBK_OK;
}
