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

/* Whether PlayStation's emulator reads a .chd of this disc. It takes every
 * sector of one for a whole one, 2352 bytes, whatever the .chd says: one made
 * from an .iso of 2048, or a .cue that says so, checks out and doesn't play. */
static bool whole_sectors(const char *path)
{
	static const uint8_t SYNC[12] = { 0, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 0 };
	char line[1024];
	uint8_t h[12];
	bool ok = true;
	FILE *f = fopen(path, "rb");

	if (!f) return false;
	if (is(path, "iso")) {
		ok = fread(h, 1, 12, f) == 12 && !memcmp(h, SYNC, 12);
	} else {
		while (ok && fgets(line, sizeof line, f)) {
			char *p = line, kind[32];

			while (isspace((unsigned char)*p)) p++;
			if (sscanf(p, "%*[Tt]%*[Rr]%*[Aa]%*[Cc]%*[Kk] %*d %31s", kind) == 1)
				ok = !strcasecmp(kind, "AUDIO") || (strlen(kind) > 5 && !strcmp(kind + strlen(kind) - 5, "/2352"));
		}
	}
	fclose(f);
	return ok;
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
	bool lost;                     /* a name too long to keep */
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
	if (nl < sizeof e->name) memcpy(e->name, p + 46, nl); else e->lost = true;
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
static int zip_one(FILE *f, const zip_entry *e, const char *to, int fd, uint64_t *done, uint64_t whole, int *last)
{
	static uint8_t in[1 << 16], out[1 << 18];
	uint8_t h[30];
	uint64_t left = e->packed, made = 0;
	uint32_t crc = 0;
	FILE *o;
	z_stream s;
	bool ok = false, end = false;

	if (e->locked || (e->method != 0 && e->method != 8)) return CV_UNZIP;
	if (fseeko(f, (off_t)e->at, SEEK_SET) != 0 || fread(h, 1, 30, f) != 30 || le32(h) != 0x04034b50 ||
	    fseeko(f, le16(h + 26) + le16(h + 28), SEEK_CUR) != 0)
		return CV_UNZIP;
	memset(&s, 0, sizeof s);
	if (!(o = fopen(to, "wb"))) return CV_PUT;   /* a name the card can't have, say */
	if (e->method == 8 && inflateInit2(&s, -15) != Z_OK) { fclose(o); return CV_UNZIP; }
	{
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
	return ok && made == e->size && crc == e->crc ? CV_OK : CV_UNZIP;
}

static int zip_unpack(const char *path, const char *into, int fd, uint64_t whole)
{
	zip_file z;
	static zip_entry e;
	uint64_t done = 0;
	int last = -1, why = CV_OK;

	if (!zip_open(&z, path)) return CV_UNZIP;
	while (!why && zip_next(&z, &e)) {
		char to[1200], *c;

		/* nothing it holds is passed over unsaid: the .zip goes after */
		if (e.lost) { why = CV_PUT; break; }
		if (!zip_wanted(e.name)) continue;
		if (!fits(snprintf(to, sizeof to, "%s/%s", into, e.name), sizeof to)) { why = CV_PUT; break; }
		for (c = to + strlen(into) + 1; (c = strchr(c, '/')); c++) { *c = '\0'; mkdir(to, 0755); *c = '/'; }
		why = zip_one(z.f, &e, to, fd, &done, whole, &last);
	}
	if (!why && z.left) why = CV_UNZIP;   /* the list stopped short */
	zip_close(&z);
	return why;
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
			if (!strcmp(folder, "PlayStation") && !whole_sectors(p)) continue;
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

/* The discs an unpacked .zip holds, however deep; past `max` they are still
 * counted. *loose: something as big as a disc that no sheet names, which
 * can't be converted and mustn't be lost. */
static void find_discs(const char *dir, char (*out)[1200], int max, int *n, bool *loose)
{
	DIR *d = opendir(dir);
	struct dirent *e;

	if (!d) { *loose = true; return; }
	while ((e = readdir(d))) {
		char p[1200];
		struct stat st;

		if (e->d_name[0] == '.' || !strcmp(e->d_name, "__MACOSX")) continue;
		if (!fits(snprintf(p, sizeof p, "%s/%s", dir, e->d_name), sizeof p) || lstat(p, &st) != 0) { *loose = true; continue; }
		if (S_ISDIR(st.st_mode)) { find_discs(p, out, max, n, loose); continue; }
		if (!S_ISREG(st.st_mode)) continue;
		if (disc_name(p)) {
			if (is(p, "iso") && named_elsewhere(dir, e->d_name, NULL)) continue;
			if (*n < max) snprintf(out[*n], sizeof out[0], "%s", p);
			(*n)++;
		} else if (st.st_size > (1 << 20) && !named_elsewhere(dir, e->d_name, NULL)) {
			*loose = true;
		}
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

/* Whether `b` is the same disc as `a` in a kind no better: beside it, with
 * its name or one of its tracks */
static bool same_disc(const char *a, const char *b)
{
	static char ta[TRACKS][256], tb[TRACKS][256];
	const char *na = base_of(a), *nb = base_of(b);
	int i, j, ka, kb;

	if (na - a != nb - b || strncmp(a, b, (size_t)(na - a)) || rank_of(a) >= rank_of(b)) return false;
	if (strlen(na) - strlen(ext_of(na)) == strlen(nb) - strlen(ext_of(nb)) &&
	    !strncasecmp(na, nb, strlen(na) - strlen(ext_of(na)))) return true;
	ka = is(a, "cue") || is(a, "gdi") ? cv_tracks(a, ta, TRACKS) : 0;
	kb = is(b, "cue") || is(b, "gdi") ? cv_tracks(b, tb, TRACKS) : 0;
	for (i = 0; i < ka; i++) for (j = 0; j < kb; j++) if (!strcasecmp(ta[i], tb[j])) return true;
	return false;
}

/* What was a .cue, .gdi or .iso is a checked .chd beside it, `now`: the
 * playlists told, then the original gone, its sheet last of all, so this is
 * done again from the start after a power cut. False when a playlist couldn't
 * be written, with nothing deleted: they name the original again. */
static bool take_over(const char *cdir, const char *was, const char *now)
{
	static char t[TRACKS][256];
	char dir[1200], from[1200], p[1700];
	const char *name = base_of(was);
	int i, nt;

	if (!fits(snprintf(from, sizeof from, "%s/%s", cdir, was), sizeof from)) return false;
	snprintf(dir, sizeof dir, "%.*s", (int)(strrchr(from, '/') - from), from);
	if (!playlists(dir, name, base_of(now)) || (strcmp(dir, cdir) && !playlists(cdir, was, now))) {
		playlists(dir, base_of(now), name);
		if (strcmp(dir, cdir)) playlists(cdir, now, was);
		return false;
	}
	sync();
	nt = is(name, "iso") ? 0 : cv_tracks(from, t, TRACKS);
	for (i = 0; i < nt; i++) {
		if (named_elsewhere(dir, t[i], name)) continue;
		if (fits(snprintf(p, sizeof p, "%s/%s", dir, t[i]), sizeof p)) unlink(p);
	}
	unlink(from);
	sync();
	return true;
}

/* The one line a power cut can't lose: what is about to be what */
static bool journal(const char *work, const char *was, const char *now)
{
	char p[1300];
	FILE *f;
	bool ok;

	if (!fits(snprintf(p, sizeof p, "%s/finishing", work), sizeof p) || !(f = fopen(p, "w"))) return false;
	fprintf(f, "%s\t%s\n", was, now);
	ok = !ferror(f) && fflush(f) == 0 && fsync(fileno(f)) == 0;
	return fclose(f) == 0 && ok;
}

int cv_recover(const char *roms, const char *folder, char *was, char *now, size_t n)
{
	char cdir[1024], p[1700], line[1300], *tab;
	int ok = 0;
	FILE *f;

	if (!fits(snprintf(cdir, sizeof cdir, "%s/%s", roms, folder), sizeof cdir) ||
	    !fits(snprintf(p, sizeof p, "%s/" CV_WORK "/finishing", cdir), sizeof p) || !(f = fopen(p, "r")))
		return 0;
	if (fgets(line, sizeof line, f) && strchr(line, '\n') && (tab = strchr(line, '\t'))) {
		line[strcspn(line, "\n")] = '\0';
		*tab = '\0';
		/* begun only if the .chd got its name: it had been checked by then */
		if (fits(snprintf(was, n, "%s", line), n) && fits(snprintf(now, n, "%s", tab + 1), n) &&
		    fits(snprintf(p, sizeof p, "%s/%s", cdir, now), sizeof p) && access(p, F_OK) == 0) {
			ok = 1;
			/* some of its tracks may be gone: the .chd is the game now,
			 * whatever else can't be done yet */
			if (fits(snprintf(p, sizeof p, "%s/%s", cdir, was), sizeof p) && access(p, F_OK) == 0)
				ok = take_over(cdir, was, now) ? 1 : -1;
		}
	}
	fclose(f);
	return ok;
}

int cv_work(const char *roms, const cv_item *it, const char *chdman, int fd)
{
	char cdir[1024], work[1100], from[1200], in[1200];
	static char disc[32][1200], made[32][1200], as[32][600];
	const char *name = base_of(it->file);
	int lead = (int)(name - it->file);
	unsigned long long want;
	bool drop[32] = { false }, loose = false;
	int n = 0, i, j, why = CV_OK, put = 0, keep = 0;

	if (it->clash || it->kind == CV_ELSEWHERE) { why = CV_PUT; goto out; }
	if (!fits(snprintf(cdir, sizeof cdir, "%s/%s", roms, it->folder), sizeof cdir) ||
	    !fits(snprintf(work, sizeof work, "%s/" CV_WORK, cdir), sizeof work) ||
	    !fits(snprintf(from, sizeof from, "%s/%s", cdir, it->file), sizeof from)) {
		why = CV_PUT;
		goto out;
	}
	/* one a power cut stopped waits for the next start */
	if (fits(snprintf(in, sizeof in, "%s/finishing", work), sizeof in) && access(in, F_OK) == 0) { why = CV_PUT; goto out; }
	rm_tree(work);
	/* the .chd is no bigger than the disc; out of a .zip, both at once */
	want = it->bytes * (it->kind == CV_ZIP ? 2 : 1) + it->bytes / 50 + SPARE;
	if (room(cdir) < want) { why = CV_FULL; goto out; }
	if (mkdir(work, 0755) != 0) { why = CV_PUT; goto out; }

	if (it->kind == CV_ZIP) {
		if (!fits(snprintf(in, sizeof in, "%s/in", work), sizeof in) || mkdir(in, 0755) != 0) { why = CV_PUT; goto done; }
		if ((why = zip_unpack(from, in, fd, it->bytes))) goto done;
		find_discs(in, disc, 32, &n, &loose);
		if (!n) { why = CV_NODISC; goto done; }
		/* the .zip goes when this is done, so every disc in it is taken or
		 * none is. A disc in two kinds is taken once, the better one */
		if (loose || n > 32) { why = CV_MIXED; goto done; }
		for (i = 0; i < n; i++)
			for (j = 0; j < n; j++) if (i != j && same_disc(disc[j], disc[i])) drop[i] = true;
		for (i = 0; i < n; i++) if (!drop[i]) {
			if (keep != i) memcpy(disc[keep], disc[i], sizeof disc[0]);
			keep++;
		}
		n = keep;
	} else {
		snprintf(disc[0], sizeof disc[0], "%s", from);
		n = 1;
	}
	/* the names they get, beside the original: a .zip of one disc gives it
	 * its own, of several each keeps its own, or its folder's when two are
	 * both "disc.gdi" */
	for (i = 0; i < n && !why; i++) {
		bool as_is = rank_of(disc[i]) == 0 || rank_of(disc[i]) == 3, twice = false;
		char sub[600], one[256], full[1700];
		const char *b = base_of(disc[i]);

		if (!as_is && !strcmp(it->folder, "PlayStation") && !whole_sectors(disc[i])) { why = CV_KIND; break; }
		if (is(disc[i], "iso") && strcmp(it->folder, "PlayStation")) { why = CV_KIND; break; }
		for (j = 0; j < n; j++) if (j != i && !strcasecmp(base_of(disc[j]), b)) twice = true;
		if (n == 1) snprintf(one, sizeof one, "%.255s", name);
		else if (twice) {
			const char *e = b - 1, *s = e;

			while (s > disc[i] && s[-1] != '/') s--;
			snprintf(one, sizeof one, "%.*s.x", (int)(e - s), s);
		} else snprintf(one, sizeof one, "%.255s", b);
		if (!fits(snprintf(sub, sizeof sub, "%.*s%s", lead, it->file, one), sizeof sub) ||
		    !with_ext(sub, as_is ? ext_of(disc[i]) : "chd", as[i], sizeof as[i]) ||
		    !fits(snprintf(full, sizeof full, "%s/%s", cdir, as[i]), sizeof full) || access(full, F_OK) == 0)
			why = CV_PUT;
		for (j = 0; j < i; j++) if (!strcasecmp(as[j], as[i])) why = CV_PUT;
	}
	/* made and checked, every one, before any has its place */
	for (i = 0; i < n && !why; i++) {
		if (rank_of(disc[i]) == 0 || rank_of(disc[i]) == 3) {
			memcpy(made[i], disc[i], sizeof made[0]);
			if (!sync_file(made[i])) why = CV_PUT;
		} else {
			snprintf(made[i], sizeof made[0], "%.1080s/%d.chd", work, i);
			why = make_chd(disc[i], made[i], chdman, fd);
		}
	}
	if (why) goto done;

	/* From here it is seconds, and isn't stopped (the launcher asks with a
	 * SIGTERM): what goes by the file's name has to follow it */
	signal(SIGTERM, SIG_IGN);
	if (it->kind == CV_DISC && !journal(work, it->file, as[0])) { why = CV_PUT; goto done; }
	for (i = 0; i < n && !why; i++) {
		char to[1700], sf[1300], st2[1800];

		snprintf(to, sizeof to, "%s/%.599s", cdir, as[i]);
		if (rename(made[i], to) != 0) { why = CV_PUT; break; }
		put++;
		/* a PlayStation disc's protection, a small file of its name beside it */
		if (it->kind == CV_ZIP && with_ext(disc[i], "sbi", sf, sizeof sf) && access(sf, F_OK) == 0 &&
		    with_ext(to, "sbi", st2, sizeof st2) && access(st2, F_OK) != 0 && rename(sf, st2) != 0)
			why = CV_PUT;
	}
	if (!why) {
		sync();
		if (it->kind == CV_ZIP) unlink(from);
		else if (!take_over(cdir, it->file, as[0])) why = CV_PUT;
	}
	if (why) {
		/* half a game is none: the .zip has it whole */
		for (i = 0; i < put; i++) {
			char to[1700];

			snprintf(to, sizeof to, "%s/%.599s", cdir, as[i]);
			unlink(to);
		}
	} else if (it->kind == CV_DISC) {
		char say[1300];
		int k = snprintf(say, sizeof say, "D%s\t%s\n", it->file, as[0]);

		if (write(fd, say, (size_t)k) < 0) { /* as tell */ }
	}
	sync();
done:
	/* a disc's journal is the launcher's to clear, once it has moved what
	 * goes by the name (cv_clean) */
	if (why || it->kind == CV_ZIP) rm_tree(work);
out:
	{
		char say[16];
		int k = snprintf(say, sizeof say, "E%d\n", why);

		if (write(fd, say, (size_t)k) < 0) { /* as tell */ }
	}
	return why;
}
