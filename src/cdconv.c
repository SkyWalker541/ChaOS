/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: disc games made .chd files. See cdconv.h. */
#include "cdconv.h"
#include "fits.h"

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/wait.h>
#include <unistd.h>
#include <zlib.h>

const char *const CV_FOLDERS[] = { "PlayStation", "Dreamcast", NULL };

#define TRACKS 99
#define SPARE  (32ull << 20)      /* left free on the card */

static const char *ext_of(const char *name)
{
	const char *dot = strrchr(name, '.');

	return dot && dot != name ? dot + 1 : "";
}

static bool is(const char *name, const char *ext) { return !strcasecmp(ext_of(name), ext); }

static const char *base_of(const char *rel)
{
	const char *s = strrchr(rel, '/');

	return s ? s + 1 : rel;
}

/* `rel` with another extension */
static bool with_ext(const char *rel, const char *ext, char *out, size_t n)
{
	const char *b = base_of(rel), *dot = strrchr(b, '.');
	int stem = dot && dot != b ? (int)(dot - rel) : (int)strlen(rel);

	return fits(snprintf(out, n, "%.*s.%s", stem, rel, ext), n);
}

static unsigned long long size_of(const char *path)
{
	struct stat st;

	return stat(path, &st) == 0 && S_ISREG(st.st_mode) ? (unsigned long long)st.st_size : 0;
}

/* ---- sheets --------------------------------------------------------------- */

static void add_track(char (*out)[256], int max, int *n, const char *s, size_t len)
{
	char one[256];
	int i;

	if (len == 0 || len >= sizeof one || *n >= max) return;
	memcpy(one, s, len);
	one[len] = '\0';
	/* only its own folder's: a path in a sheet is nobody's to follow */
	if (strchr(one, '/') || strchr(one, '\\') || !strcmp(one, ".") || !strcmp(one, "..")) return;
	for (i = 0; i < *n; i++) if (!strcasecmp(out[i], one)) return;
	memcpy(out[(*n)++], one, len + 1);
}

int cv_tracks(const char *sheet, char (*out)[256], int max)
{
	FILE *f = fopen(sheet, "r");
	char line[1024];
	int n = 0;
	bool gdi = is(sheet, "gdi");

	if (!f) return 0;
	while (fgets(line, sizeof line, f)) {
		char *p = line, *q;

		if (!strncmp(p, "\xEF\xBB\xBF", 3)) p += 3;
		while (isspace((unsigned char)*p)) p++;
		if (gdi) {
			/* "3 45000 4 2352 track03.bin 0", the name quoted if it has spaces */
			int k;

			for (k = 0; k < 4 && *p; k++) {
				while (*p && !isspace((unsigned char)*p)) p++;
				while (isspace((unsigned char)*p)) p++;
			}
			if (!*p) continue;
		} else {
			if (strncasecmp(p, "FILE", 4) || !isspace((unsigned char)p[4])) continue;
			p += 5;
			while (isspace((unsigned char)*p)) p++;
		}
		if (*p == '"') {
			q = strchr(++p, '"');
			if (q) add_track(out, max, &n, p, (size_t)(q - p));
		} else {
			q = p;
			while (*q && !isspace((unsigned char)*q)) q++;
			add_track(out, max, &n, p, (size_t)(q - p));
		}
	}
	fclose(f);
	return n;
}

/* A disc's bytes: its tracks', or the file itself */
static unsigned long long disc_bytes(const char *dir, const char *name)
{
	static char t[TRACKS][256];
	char p[1200];
	unsigned long long all = 0;
	int i, n;

	if (!fits(snprintf(p, sizeof p, "%s/%s", dir, name), sizeof p)) return 0;
	if (is(name, "iso")) return size_of(p);
	n = cv_tracks(p, t, TRACKS);
	for (i = 0; i < n; i++) {
		char tp[1200];
		unsigned long long one;

		if (!fits(snprintf(tp, sizeof tp, "%s/%s", dir, t[i]), sizeof tp)) return 0;
		if (!(one = size_of(tp))) return 0;     /* a track isn't there: no whole disc */
		all += one;
	}
	return all;
}

/* ---- a .zip ---------------------------------------------------------------
 *
 * Read here rather than by the system's unzip, which takes a damaged file that
 * isn't compressed for a good one and opens nothing over 4 GB. */

static uint16_t le16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t le32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static uint64_t le64(const uint8_t *p) { return le32(p) | (uint64_t)le32(p + 4) << 32; }

typedef struct {
	char name[512];
	uint64_t size, packed, at;     /* at: its local header */
	uint32_t crc;
	int method;                    /* 0 stored, 8 deflate */
	bool locked;
} zip_entry;

typedef struct { FILE *f; uint8_t *dir, *p, *end; uint64_t left; } zip_file;

static void zip_close(zip_file *z)
{
	free(z->dir);
	if (z->f) fclose(z->f);
	memset(z, 0, sizeof *z);
}

static bool zip_open(zip_file *z, const char *path)
{
	static uint8_t tail[65557 + 20];
	int64_t size, from;
	uint64_t dlen, doff;
	size_t got, i;

	memset(z, 0, sizeof *z);
	if (!(z->f = fopen(path, "rb"))) return false;
	if (fseeko(z->f, 0, SEEK_END) != 0 || (size = ftello(z->f)) < 22) goto bad;
	from = size > (int64_t)sizeof tail ? size - (int64_t)sizeof tail : 0;
	if (fseeko(z->f, from, SEEK_SET) != 0) goto bad;
	got = fread(tail, 1, sizeof tail, z->f);
	if (got < 22) goto bad;
	for (i = got - 22; le32(tail + i) != 0x06054b50; i--) if (i == 0) goto bad;
	z->left = le16(tail + i + 10);
	dlen = le32(tail + i + 12);
	doff = le32(tail + i + 16);
	if ((z->left == 0xffff || dlen == 0xffffffffu || doff == 0xffffffffu) && i >= 20 && le32(tail + i - 20) == 0x07064b50) {
		uint8_t e[56];

		if (fseeko(z->f, (off_t)le64(tail + i - 20 + 8), SEEK_SET) != 0 || fread(e, 1, 56, z->f) != 56 || le32(e) != 0x06064b50) goto bad;
		z->left = le64(e + 32);
		dlen = le64(e + 40);
		doff = le64(e + 48);
	}
	if (dlen > (8u << 20) || doff > (uint64_t)size || !(z->dir = malloc((size_t)dlen + 1)) ||
	    fseeko(z->f, (off_t)doff, SEEK_SET) != 0 || fread(z->dir, 1, (size_t)dlen, z->f) != dlen)
		goto bad;
	z->p = z->dir;
	z->end = z->dir + dlen;
	return true;
bad:
	zip_close(z);
	return false;
}

/* The next one; false after the last, or where the list is damaged */
static bool zip_next(zip_file *z, zip_entry *e)
{
	size_t nl, xl, skip;
	const uint8_t *p = z->p, *x;

	if (!z->left || z->end - p < 46 || le32(p) != 0x02014b50) return false;
	nl = le16(p + 28);
	xl = le16(p + 30);
	skip = 46 + nl + xl + le16(p + 32);
	if ((size_t)(z->end - p) < skip) return false;
	z->left--;
	z->p += skip;
	memset(e, 0, sizeof *e);
	/* one too long to keep is one with no name: passed over */
	if (nl < sizeof e->name) memcpy(e->name, p + 46, nl);
	e->locked = le16(p + 8) & 1;
	e->method = le16(p + 10);
	e->crc = le32(p + 16);
	e->packed = le32(p + 20);
	e->size = le32(p + 24);
	e->at = le32(p + 42);
	for (x = p + 46 + nl; x + 4 <= p + 46 + nl + xl; x += 4 + le16(x + 2)) {
		const uint8_t *v = x + 4, *ve = v + le16(x + 2);

		if (le16(x) != 1 || ve > p + 46 + nl + xl) continue;
		if (e->size == 0xffffffffu && v + 8 <= ve) { e->size = le64(v); v += 8; }
		if (e->packed == 0xffffffffu && v + 8 <= ve) { e->packed = le64(v); v += 8; }
		if (e->at == 0xffffffffu && v + 8 <= ve) e->at = le64(v);
	}
	return true;
}

static bool disc_name(const char *name)
{
	return is(name, "cue") || is(name, "gdi") || is(name, "iso") || is(name, "chd") || is(name, "cdi") || is(name, "pbp");
}

/* A name in a .zip that is unpacked: a file's, inside the folder it goes to */
static bool zip_wanted(const char *name)
{
	const char *b = base_of(name), *c;

	if (!b[0] || b[0] == '.' || name[0] == '/' || strchr(name, '\\') || !strncmp(name, "__MACOSX/", 9)) return false;
	for (c = name; c; c = strchr(c, '/') ? strchr(c, '/') + 1 : NULL)
		if (!strncmp(c, "../", 3) || !strncmp(c, "./", 2)) return false;
	return true;
}

/* Whether a .zip has a disc in it: its bytes unpacked into *bytes; *locked
 * for one with a password, a computer's job */
static bool zip_disc(const char *path, unsigned long long *bytes, bool *locked)
{
	zip_file z;
	static zip_entry e;
	bool disc = false;

	*bytes = 0;
	*locked = false;
	if (!zip_open(&z, path)) return false;
	while (zip_next(&z, &e)) {
		if (!zip_wanted(e.name)) continue;
		*bytes += e.size;
		if (e.locked || (e.method != 0 && e.method != 8)) *locked = true;
		if (disc_name(e.name)) disc = true;
	}
	zip_close(&z);
	return disc;
}

static void tell(int fd, const char *fmt, int step, int pct);

/* One file of it, checked against its length and its CRC */
static bool zip_one(FILE *f, const zip_entry *e, const char *to, int fd, uint64_t *done, uint64_t whole, int *last)
{
	static uint8_t in[1 << 16], out[1 << 18];
	uint8_t h[30];
	uint64_t left = e->packed, made = 0;
	uint32_t crc = 0;
	FILE *o;
	z_stream s;
	bool ok = false, end = false;

	if (e->locked || (e->method != 0 && e->method != 8)) return false;
	if (fseeko(f, (off_t)e->at, SEEK_SET) != 0 || fread(h, 1, 30, f) != 30 || le32(h) != 0x04034b50 ||
	    fseeko(f, le16(h + 26) + le16(h + 28), SEEK_CUR) != 0)
		return false;
	memset(&s, 0, sizeof s);
	if (e->method == 8 && inflateInit2(&s, -15) != Z_OK) return false;
	if ((o = fopen(to, "wb"))) {
		ok = true;
		while (ok && left && !end) {
			size_t n = fread(in, 1, left < sizeof in ? (size_t)left : sizeof in, f);
			int pct;

			if (!n) { ok = false; break; }
			left -= n;
			s.next_in = in;
			s.avail_in = (uInt)n;
			do {
				const uint8_t *b = in;
				size_t k = n;

				if (e->method == 8) {
					int r;

					s.next_out = out;
					s.avail_out = sizeof out;
					r = inflate(&s, Z_NO_FLUSH);
					if (r == Z_STREAM_END) end = true;
					else if (r != Z_OK && r != Z_BUF_ERROR) { ok = false; break; }
					b = out;
					k = sizeof out - s.avail_out;
				}
				crc = (uint32_t)crc32(crc, b, (uInt)k);
				made += k;
				/* more than it says is damaged, or meant to fill the card */
				if (made > e->size || fwrite(b, 1, k, o) != k) { ok = false; break; }
			} while (e->method == 8 && !end && s.avail_out == 0);
			pct = whole ? (int)((*done + made) * 100 / whole) : 0;
			if (pct != *last) tell(fd, "P%d %d\n", 0, *last = pct);
		}
		if (fclose(o) != 0) ok = false;
	}
	if (e->method == 8) inflateEnd(&s);
	*done += made;
	return ok && made == e->size && crc == e->crc;
}

static bool zip_unpack(const char *path, const char *into, int fd, uint64_t whole)
{
	zip_file z;
	static zip_entry e;
	uint64_t done = 0;
	bool ok = true;
	int last = -1;

	if (!zip_open(&z, path)) return false;
	while (ok && zip_next(&z, &e)) {
		char to[1200], *c;

		if (!zip_wanted(e.name)) continue;
		if (!fits(snprintf(to, sizeof to, "%s/%s", into, e.name), sizeof to)) { ok = false; break; }
		for (c = to + strlen(into) + 1; (c = strchr(c, '/')); c++) { *c = '\0'; mkdir(to, 0755); *c = '/'; }
		ok = zip_one(z.f, &e, to, fd, &done, whole, &last);
	}
	if (z.left) ok = false;           /* the list stopped short */
	zip_close(&z);
	return ok;
}

/* ---- looking --------------------------------------------------------------- */

/* Whether a .cue or .gdi in `dir` other than `but` names this file */
static bool named_elsewhere(const char *dir, const char *file, const char *but)
{
	static char t[TRACKS][256];
	DIR *d = opendir(dir);
	struct dirent *e;
	bool hit = false;
	int i, n;

	if (!d) return true;
	while (!hit && (e = readdir(d))) {
		char p[1200];

		if (e->d_name[0] == '.' || (but && !strcmp(e->d_name, but)) || !(is(e->d_name, "cue") || is(e->d_name, "gdi"))) continue;
		if (!fits(snprintf(p, sizeof p, "%s/%s", dir, e->d_name), sizeof p)) continue;
		n = cv_tracks(p, t, TRACKS);
		for (i = 0; i < n; i++) if (!strcasecmp(t[i], file)) hit = true;
	}
	closedir(d);
	return hit;
}

static int look_in(const char *cdir, const char *folder, const char *sub, cv_item *out, int max, bool down)
{
	char dir[1100];
	DIR *d;
	struct dirent *e;
	int n = 0;

	if (!fits(snprintf(dir, sizeof dir, "%s%s%s", cdir, sub[0] ? "/" : "", sub), sizeof dir) || !(d = opendir(dir))) return 0;
	while (n < max && (e = readdir(d))) {
		cv_item *it = &out[n];
		char p[1400], chd[600], rel[600];
		struct stat st;
		bool big = false;

		if (e->d_name[0] == '.') continue;
		if (!fits(snprintf(p, sizeof p, "%s/%s", dir, e->d_name), sizeof p) || stat(p, &st) != 0) continue;
		if (S_ISDIR(st.st_mode)) {
			if (down) n += look_in(cdir, folder, e->d_name, out + n, max - n, false);
			continue;
		}
		memset(it, 0, sizeof *it);
		snprintf(it->folder, sizeof it->folder, "%s", folder);
		if (!fits(snprintf(rel, sizeof rel, "%s%s%s", sub, sub[0] ? "/" : "", e->d_name), sizeof it->file)) continue;
		snprintf(it->file, sizeof it->file, "%.*s", (int)sizeof it->file - 1, rel);
		if (is(e->d_name, "cue") || is(e->d_name, "gdi") ||
		    (is(e->d_name, "iso") && !strcmp(folder, "PlayStation"))) {
			if (is(e->d_name, "iso") && named_elsewhere(dir, e->d_name, NULL)) continue;
			it->kind = CV_DISC;
			if (!(it->bytes = disc_bytes(dir, e->d_name))) continue;
		} else if (is(e->d_name, "zip")) {
			if (!zip_disc(p, &it->bytes, &big)) continue;
			it->kind = big ? CV_ELSEWHERE : CV_ZIP;
			if (big) it->bytes = (unsigned long long)st.st_size;
		} else if (is(e->d_name, "7z") || is(e->d_name, "rar")) {
			it->kind = CV_ELSEWHERE;
			it->bytes = (unsigned long long)st.st_size;
		} else {
			continue;
		}
		if (it->kind != CV_ELSEWHERE && with_ext(it->file, "chd", chd, sizeof chd) &&
		    fits(snprintf(p, sizeof p, "%s/%s", cdir, chd), sizeof p) && access(p, F_OK) == 0)
			it->clash = true;
		n++;
	}
	closedir(d);
	return n;
}

static int by_name(const void *a, const void *b)
{
	const cv_item *x = a, *y = b;

	return x->kind != y->kind && (x->kind == CV_ELSEWHERE || y->kind == CV_ELSEWHERE) ? (int)x->kind - (int)y->kind
	                                                                                 : strcasecmp(x->file, y->file);
}

int cv_scan(const char *roms, const char *folder, cv_item *out, int max)
{
	char dir[1024];
	int n;

	if (!fits(snprintf(dir, sizeof dir, "%s/%s", roms, folder), sizeof dir)) return 0;
	n = look_in(dir, folder, "", out, max, true);
	qsort(out, (size_t)n, sizeof *out, by_name);
	return n;
}

/* ---- the work -------------------------------------------------------------- */

static void rm_tree(const char *path)
{
	DIR *d = opendir(path);
	struct dirent *e;

	if (d) {
		while ((e = readdir(d))) {
			char p[2048];
			struct stat st;

			if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
			if (!fits(snprintf(p, sizeof p, "%s/%s", path, e->d_name), sizeof p) || lstat(p, &st) != 0) continue;
			if (S_ISDIR(st.st_mode)) rm_tree(p); else unlink(p);
		}
		closedir(d);
	}
	rmdir(path);
}

void cv_clean(const char *roms, const char *folder)
{
	char p[1100];

	if (fits(snprintf(p, sizeof p, "%s/%s/" CV_WORK, roms, folder), sizeof p) && access(p, F_OK) == 0) rm_tree(p);
}

static unsigned long long room(const char *dir)
{
	struct statvfs v;

	return statvfs(dir, &v) == 0 ? (unsigned long long)v.f_bavail * v.f_frsize : 0;
}

static void tell(int fd, const char *fmt, int step, int pct)
{
	char b[32];
	int n = snprintf(b, sizeof b, fmt, step, pct);

	if (write(fd, b, (size_t)n) < 0) { /* nobody there: the work goes on */ }
}

/* chdman run to its end, how far it says it is told as step `step`'s */
static bool run(char *const argv[], int fd, int step)
{
	int p[2], st = -1, last = -1;
	pid_t pid;
	char buf[512];
	size_t keep = 0;

	if (pipe(p) != 0) return false;
	fflush(NULL);
	if ((pid = fork()) == 0) {
		int null = open("/dev/null", O_RDWR);

		dup2(null, 0);
		dup2(p[1], 1);
		dup2(p[1], 2);
		close(p[0]);
		execv(argv[0], argv);
		_exit(127);
	}
	close(p[1]);
	if (pid < 0) { close(p[0]); return false; }
	for (;;) {
		struct pollfd pf = { p[0], POLLIN, 0 };
		int r = poll(&pf, 1, 500), pct = -1;

		if (r > 0) {
			ssize_t got = read(p[0], buf + keep, sizeof buf - 1 - keep);
			char *c;

			if (got <= 0) break;
			keep += (size_t)got;
			buf[keep] = '\0';
			for (c = buf; (c = strchr(c, '%')); c++) {
				char *s = c;

				while (s > buf && (isdigit((unsigned char)s[-1]) || s[-1] == '.')) s--;
				if (s < c && !strncmp(c, "% complete", 10)) pct = atoi(s);
			}
			if (keep > 200) { memmove(buf, buf + keep - 40, 41); keep = 40; }
		}
		if (pct > 100) pct = 100;
		if (pct >= 0 && pct != last) tell(fd, "P%d %d\n", step, last = pct);
	}
	close(p[0]);
	while (waitpid(pid, &st, 0) < 0 && errno == EINTR) { }
	return WIFEXITED(st) && WEXITSTATUS(st) == 0;
}

/* The discs an unpacked .zip holds, a folder or two down */
static void find_discs(const char *dir, char (*out)[1200], int max, int *n, int deep)
{
	DIR *d = opendir(dir);
	struct dirent *e;

	if (!d) return;
	while ((e = readdir(d))) {
		char p[1200];
		struct stat st;

		if (e->d_name[0] == '.' || !strcmp(e->d_name, "__MACOSX")) continue;
		if (!fits(snprintf(p, sizeof p, "%s/%s", dir, e->d_name), sizeof p) || lstat(p, &st) != 0) continue;
		if (S_ISDIR(st.st_mode)) { if (deep > 0) find_discs(p, out, max, n, deep - 1); continue; }
		if (*n < max && S_ISREG(st.st_mode) &&
		    disc_name(p))
			snprintf(out[(*n)++], sizeof out[0], "%s", p);
	}
	closedir(d);
}

static int rank_of(const char *p)
{
	return is(p, "chd") ? 0 : is(p, "gdi") ? 1 : is(p, "cue") ? 2 : is(p, "cdi") || is(p, "pbp") ? 3 : 4;
}

static bool sync_file(const char *path)
{
	int fd = open(path, O_RDONLY);
	bool ok = fd >= 0 && fsync(fd) == 0;

	if (fd >= 0) close(fd);
	return ok;
}

/* The playlists of `dir` that name `was` told it is `now` */
static bool playlists(const char *dir, const char *was, const char *now)
{
	DIR *d = opendir(dir);
	struct dirent *e;
	bool ok = true;

	if (!d) return true;
	while ((e = readdir(d))) {
		char p[1200], tmp[1210], line[1024];
		FILE *in, *to;
		bool hit = false, whole;

		if (e->d_name[0] == '.' || !is(e->d_name, "m3u")) continue;
		if (!fits(snprintf(p, sizeof p, "%s/%s", dir, e->d_name), sizeof p)) continue;
		snprintf(tmp, sizeof tmp, "%s.new", p);
		if (!(in = fopen(p, "r"))) continue;
		if (!(to = fopen(tmp, "w"))) { fclose(in); ok = false; continue; }
		while (fgets(line, sizeof line, in)) {
			size_t k = strcspn(line, "\r\n"), at = strncmp(line, "\xEF\xBB\xBF", 3) ? 0 : 3;
			char end[4];

			snprintf(end, sizeof end, "%s", line + k);
			line[k] = '\0';
			if (!strncmp(line + at, "./", 2)) at += 2;
			if (!strcasecmp(line + at, was)) { hit = true; fprintf(to, "%.*s%s%s", (int)at, line, now, end); }
			else fprintf(to, "%s%s", line, end);
		}
		fclose(in);
		whole = !ferror(to) && fflush(to) == 0 && fsync(fileno(to)) == 0;
		if (fclose(to) != 0) whole = false;
		if (!hit || !whole || rename(tmp, p) != 0) {
			unlink(tmp);
			if (hit) ok = false;
		}
	}
	closedir(d);
	return ok;
}

/* A disc converted into `to` and checked */
static int make_chd(const char *from, const char *to, const char *chdman, int fd)
{
	char *make[] = { (char *)chdman, (char *)"createcd", (char *)"-f", (char *)"-i", (char *)from, (char *)"-o", (char *)to,
	                 (char *)"-c", (char *)"cdzl,cdfl", NULL };
	char *check[] = { (char *)chdman, (char *)"verify", (char *)"-i", (char *)to, NULL };

	if (!run(make, fd, 1) || !size_of(to)) return CV_CONVERT;
	if (!sync_file(to)) return CV_PUT;
	return run(check, fd, 2) ? CV_OK : CV_CHECK;
}

int cv_work(const char *roms, const cv_item *it, const char *chdman, int fd)
{
	char cdir[1024], dir[1100], work[1100], from[1200], made[1200], to[1700], rel[600];
	static char disc[32][1200];
	static char t[TRACKS][256];
	const char *name = base_of(it->file);
	unsigned long long want;
	int n = 0, i, nt, why = CV_OK, best = 9, put = 0;

	if (it->clash || it->kind == CV_ELSEWHERE) { why = CV_PUT; goto out; }
	if (!fits(snprintf(cdir, sizeof cdir, "%s/%s", roms, it->folder), sizeof cdir) ||
	    !fits(snprintf(work, sizeof work, "%s/" CV_WORK, cdir), sizeof work) ||
	    !fits(snprintf(from, sizeof from, "%s/%s", cdir, it->file), sizeof from) ||
	    !fits(snprintf(dir, sizeof dir, "%.*s", (int)(strrchr(from, '/') - from), from), sizeof dir)) {
		why = CV_PUT;
		goto out;
	}
	rm_tree(work);
	/* the .chd is no bigger than the disc; out of a .zip, both at once */
	want = it->bytes * (it->kind == CV_ZIP ? 2 : 1) + it->bytes / 50 + SPARE;
	if (room(cdir) < want) { why = CV_FULL; goto out; }
	if (mkdir(work, 0755) != 0) { why = CV_PUT; goto out; }

	if (it->kind == CV_ZIP) {
		char in[1200];

		snprintf(in, sizeof in, "%s/in", work);
		if (mkdir(in, 0755) != 0 || !zip_unpack(from, in, fd, it->bytes)) { why = CV_UNZIP; goto done; }
		find_discs(in, disc, 32, &n, 2);
		/* a disc in two kinds is taken once: the best there is */
		for (i = 0; i < n; i++) if (rank_of(disc[i]) < best) best = rank_of(disc[i]);
		for (i = 0; i < n; ) {
			if (rank_of(disc[i]) == best || (best == 0 && rank_of(disc[i]) == 0)) i++;
			else memmove(disc[i], disc[i + 1], sizeof disc[0] * (size_t)(--n - i));
		}
		if (!n) { why = CV_NODISC; goto done; }
	} else {
		snprintf(disc[0], sizeof disc[0], "%s", from);
		n = 1;
	}
	for (i = 0; i < n && !why; i++) {
		bool as_is = is(disc[i], "chd") || is(disc[i], "cdi") || is(disc[i], "pbp");
		const char *ext = as_is ? ext_of(disc[i]) : "chd", *as = n == 1 ? name : base_of(disc[i]);
		char sub[600];

		/* beside the original: a .zip of one disc gives it its name, of
		 * several each its own */
		if (!fits(snprintf(sub, sizeof sub, "%.*s%.255s", (int)(name - it->file), it->file, as), sizeof sub)) { why = CV_PUT; break; }
		if (!with_ext(sub, ext, rel, sizeof rel) || !fits(snprintf(to, sizeof to, "%s/%s", cdir, rel), sizeof to)) { why = CV_PUT; break; }
		if (access(to, F_OK) == 0) { why = CV_PUT; break; }
		if (as_is) {
			memcpy(made, disc[i], sizeof made);
			if (!sync_file(made)) why = CV_PUT;
		} else {
			snprintf(made, sizeof made, "%s/%d.chd", work, i);
			why = make_chd(disc[i], made, chdman, fd);
		}
		if (!why && rename(made, to) != 0) why = CV_PUT;
		if (!why) put++;
		/* a PlayStation disc's protection, a small file of its name beside it */
		if (!why && it->kind == CV_ZIP) {
			char sf[1300], st2[1800];

			if (with_ext(disc[i], "sbi", sf, sizeof sf) && access(sf, F_OK) == 0 &&
			    with_ext(to, "sbi", st2, sizeof st2) && access(st2, F_OK) != 0 && rename(sf, st2) != 0)
				why = CV_PUT;
		}
	}
	if (why && put) {
		/* some of a .zip's discs: none, rather than half a game */
		for (i = 0; i < put; i++) {
			const char *as = n == 1 ? name : base_of(disc[i]);
			const char *ext = is(disc[i], "chd") || is(disc[i], "cdi") || is(disc[i], "pbp") ? ext_of(disc[i]) : "chd";
			char sub[600];

			(void)fits(snprintf(sub, sizeof sub, "%.*s%.255s", (int)(name - it->file), it->file, as), sizeof sub);
			if (with_ext(sub, ext, rel, sizeof rel) && fits(snprintf(to, sizeof to, "%s/%s", cdir, rel), sizeof to)) unlink(to);
		}
	}
	if (why) goto done;
	sync();
	if (it->kind == CV_DISC) {
		char now[600];

		with_ext(it->file, "chd", now, sizeof now);
		/* told before the original goes: a playlist never names nothing */
		if (!playlists(dir, name, base_of(now)) || (strcmp(dir, cdir) && !playlists(cdir, it->file, now))) {
			snprintf(to, sizeof to, "%s/%s", cdir, now);
			playlists(dir, base_of(now), name);
			if (strcmp(dir, cdir)) playlists(cdir, now, it->file);
			unlink(to);
			why = CV_PUT;
			goto done;
		}
		nt = is(name, "iso") ? 0 : cv_tracks(from, t, TRACKS);
		for (i = 0; i < nt; i++) {
			if (named_elsewhere(dir, t[i], name)) continue;
			if (fits(snprintf(to, sizeof to, "%s/%s", dir, t[i]), sizeof to)) unlink(to);
		}
		unlink(from);
		{
			char say[1300];
			int k = snprintf(say, sizeof say, "D%s\t%s\n", it->file, now);

			if (write(fd, say, (size_t)k) < 0) { /* as tell */ }
		}
	} else {
		unlink(from);
	}
	sync();
done:
	rm_tree(work);
out:
	{
		char say[16];
		int k = snprintf(say, sizeof say, "E%d\n", why);

		if (write(fd, say, (size_t)k) < 0) { /* as tell */ }
	}
	return why;
}
