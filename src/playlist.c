/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: Muse's playlists as M3U files. See playlist.h. */
#include "playlist.h"

#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

static int file_of(const char *card, const char *name, const char *ext, char *out, int cap)
{
	int n = snprintf(out, (size_t)cap, "%s/%s/%s%s", card, PL_DIR, name, ext);

	return n > 0 && n < cap;
}

/* The playlist's own file: .m3u, or a .m3u8 copied in from elsewhere */
static bool find_file(const char *card, const char *name, char *out, int cap)
{
	struct stat st;

	if (file_of(card, name, ".m3u", out, cap) && !stat(out, &st)) return true;
	if (file_of(card, name, ".m3u8", out, cap) && !stat(out, &st)) return true;
	return false;
}

static int cmp_name(const void *a, const void *b)
{
	return strcasecmp((const char *)a, (const char *)b);
}

int pl_list(const char *card, char (*names)[PL_NAME], int max)
{
	char dir[1024];
	DIR *d;
	struct dirent *e;
	int n = 0;

	snprintf(dir, sizeof dir, "%s/%s", card, PL_DIR);
	if (!(d = opendir(dir))) return 0;
	while ((e = readdir(d)) && n < max) {
		const char *dot = strrchr(e->d_name, '.');
		size_t len;

		if (e->d_name[0] == '.' || !dot) continue;    /* macOS's ._ files too */
		if (strcasecmp(dot, ".m3u") && strcasecmp(dot, ".m3u8")) continue;
		len = (size_t)(dot - e->d_name);
		if (!len || len >= PL_NAME) continue;
		memcpy(names[n], e->d_name, len);
		names[n][len] = '\0';
		/* a name twice (A.m3u and A.m3u8): listed once */
		{
			int k;

			for (k = 0; k < n && strcasecmp(names[k], names[n]); k++) { }
			if (k < n) continue;
		}
		n++;
	}
	closedir(d);
	qsort(names, (size_t)n, sizeof *names, cmp_name);
	return n;
}

/* "a/b/../c/./d" to "a/c/d"; false when ".." would leave the start */
static bool normalise(char *p)
{
	char *seg[128];
	int n = 0, i;
	char *s = p, *t;
	char out[1024];
	size_t at = 0;

	while (s && *s) {
		t = strchr(s, '/');
		if (t) *t = '\0';
		if (!*s || !strcmp(s, ".")) {
		} else if (!strcmp(s, "..")) {
			if (!n) return false;
			n--;
		} else {
			if (n >= (int)(sizeof seg / sizeof seg[0])) return false;
			seg[n++] = s;
		}
		s = t ? t + 1 : NULL;
	}
	for (i = 0; i < n; i++) {
		size_t l = strlen(seg[i]);

		if (at + l + 2 > sizeof out) return false;
		if (i) out[at++] = '/';
		memcpy(out + at, seg[i], l);
		at += l;
	}
	out[at] = '\0';
	memcpy(p, out, at + 1);
	return at > 0;
}

bool pl_resolve(const char *card, const char *line, char *out, int cap)
{
	char buf[1024];
	size_t cl = strlen(card), i, n;

	while (*line == ' ' || *line == '\t') line++;
	if (!strncmp(line, "\xEF\xBB\xBF", 3)) line += 3;
	if (!*line || *line == '#') return false;
	n = strcspn(line, "\r\n");
	while (n && (line[n - 1] == ' ' || line[n - 1] == '\t')) n--;
	if (!n || n >= sizeof buf - 32) return false;
	if (!strncmp(line, "file://", 7)) { line += 7; n -= 7; }
	memcpy(buf, line, n);
	buf[n] = '\0';
	for (i = 0; i < n; i++) if (buf[i] == '\\') buf[i] = '/';
	if (buf[0] == '/') {
		/* a full path: only one on this card */
		if (strncmp(buf, card, cl) || buf[cl] != '/') return false;
		memmove(buf, buf + cl + 1, strlen(buf + cl + 1) + 1);
	} else if (!strncmp(buf, "Music/", 6)) {
		/* from the card's root already */
	} else {
		char rel[1024];

		if (snprintf(rel, sizeof rel, "%s/%s", PL_DIR, buf) >= (int)sizeof rel) return false;
		memcpy(buf, rel, strlen(rel) + 1);
	}
	if (!normalise(buf)) return false;
	if ((int)strlen(buf) >= cap) return false;
	memcpy(out, buf, strlen(buf) + 1);
	return true;
}

int pl_read(const char *card, const char *name, char ***songs)
{
	char file[1024], line[1100], path[1024];
	FILE *f;
	char **v = NULL;
	int n = 0, cap = 0;

	*songs = NULL;
	if (!find_file(card, name, file, sizeof file) || !(f = fopen(file, "r"))) return -1;
	while (fgets(line, sizeof line, f) && n < PL_SONGS) {
		if (!strchr(line, '\n') && !feof(f)) {           /* too long: passed over */
			int c;

			while ((c = fgetc(f)) != EOF && c != '\n') { }
			continue;
		}
		if (!pl_resolve(card, line, path, sizeof path)) continue;
		if (n == cap) {
			char **nv = realloc(v, (size_t)(cap ? cap * 2 : 32) * sizeof *v);

			if (!nv) break;
			v = nv;
			cap = cap ? cap * 2 : 32;
		}
		if (!(v[n] = strdup(path))) break;
		n++;
	}
	fclose(f);
	*songs = v;
	return n;
}

void pl_free(char **songs, int n)
{
	int i;

	for (i = 0; songs && i < n; i++) free(songs[i]);
	free(songs);
}

/* A song from the card's root as the playlist's line: "../Artist/x.mp3" for
 * one under Music, its card path otherwise */
static void line_of(const char *song, FILE *f)
{
	if (!strncmp(song, "Music/", 6)) fprintf(f, "../%s\n", song + 6);
	else fprintf(f, "%s\n", song);
}

bool pl_write(const char *card, const char *name, char *const *songs, int n)
{
	char dir[1024], file[1024], tmp[1100];
	FILE *f;
	int i;
	bool ok;

	snprintf(dir, sizeof dir, "%s/Music", card);
	mkdir(dir, 0755);
	snprintf(dir, sizeof dir, "%s/%s", card, PL_DIR);
	if (mkdir(dir, 0755) && errno != EEXIST) return false;
	/* write over the one there, .m3u8 or .m3u; a new one as .m3u */
	if (!find_file(card, name, file, sizeof file) && !file_of(card, name, ".m3u", file, sizeof file))
		return false;
	snprintf(tmp, sizeof tmp, "%s.new", file);
	if (!(f = fopen(tmp, "w"))) return false;
	fputs("#EXTM3U\n", f);
	for (i = 0; i < n; i++) line_of(songs[i], f);
	ok = !ferror(f);
	ok = !fflush(f) && ok;
	ok = !fsync(fileno(f)) && ok;
	ok = !fclose(f) && ok;
	if (!ok || rename(tmp, file)) { unlink(tmp); return false; }
	return true;
}

int pl_add(const char *card, const char *name, char *const *add, int na)
{
	char **cur = NULL, **all;
	int n = pl_read(card, name, &cur), i, k, added = 0;

	if (n < 0) n = 0;                     /* a new one */
	if (!(all = malloc((size_t)(n + na + 1) * sizeof *all))) { pl_free(cur, n); return -1; }
	for (i = 0; i < n; i++) all[i] = cur[i];
	for (i = 0; i < na; i++) {
		for (k = 0; k < n + added && strcmp(all[k], add[i]); k++) { }
		if (k < n + added) continue;        /* in it already */
		all[n + added++] = add[i];
	}
	if (!pl_write(card, name, all, n + added)) added = -1;
	free(all);
	pl_free(cur, n);
	return added;
}

bool pl_remove(const char *card, const char *name, int index)
{
	char **cur = NULL;
	int n = pl_read(card, name, &cur);
	bool ok;

	if (n < 0) return false;
	if (index < 0 || index >= n) { pl_free(cur, n); return false; }
	free(cur[index]);
	memmove(cur + index, cur + index + 1, (size_t)(n - index - 1) * sizeof *cur);
	ok = pl_write(card, name, cur, n - 1);
	pl_free(cur, n - 1);
	return ok;
}

bool pl_exists(const char *card, const char *name)
{
	char file[1024];

	return find_file(card, name, file, sizeof file);
}

bool pl_rename(const char *card, const char *from, const char *to)
{
	char a[1024], b[1024];
	const char *ext;

	if (!find_file(card, from, a, sizeof a)) return false;
	if (!strcasecmp(from, to)) {
		/* only the letters' case: a FAT card holds one of either */
	} else if (pl_exists(card, to)) {
		return false;
	}
	ext = strrchr(a, '.');
	if (!file_of(card, to, ext, b, sizeof b)) return false;
	return !rename(a, b);
}

bool pl_delete(const char *card, const char *name)
{
	char file[1024];

	return find_file(card, name, file, sizeof file) && !unlink(file);
}

bool pl_clean_name(const char *in, char *out, int cap)
{
	int n = 0;
	const unsigned char *s = (const unsigned char *)in;

	if (cap <= 0) return false;
	for (; *s && n < cap - 1; s++) {
		if (*s < 0x20 || *s == 0x7F || strchr("/\\:*?\"<>|", *s)) continue;
		out[n++] = (char)*s;
	}
	/* cut short: not in the middle of a character */
	if (*s) while (n && ((unsigned char)out[n - 1] & 0xC0) == 0x80) n--;
	if (*s && n && ((unsigned char)out[n - 1] & 0xC0) == 0xC0) n--;
	out[n] = '\0';
	while (n && (out[n - 1] == ' ' || out[n - 1] == '.')) out[--n] = '\0';
	{
		int lead = 0;

		while (out[lead] == ' ' || out[lead] == '.') lead++;
		if (lead) memmove(out, out + lead, (size_t)(n - lead + 1));
	}
	return out[0] != '\0';
}
