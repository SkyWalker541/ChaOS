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

/* The file's lines as they are, for an edit that keeps every one it
 * doesn't change: a computer's #EXTINF lines, songs on another card, lines
 * too long for pl_read (the separate review's concern, kept here: an edit
 * here mustn't lose what another player wrote). NULL, 0 when missing. */
static char **raw_lines(const char *card, const char *name, int *n, bool *ok)
{
	char file[1024], *line = NULL, **v = NULL;
	size_t cap = 0;
	ssize_t len;
	int k = 0, vc = 0;
	FILE *f;

	*n = 0;
	*ok = true;
	if (!find_file(card, name, file, sizeof file)) return NULL;
	if (!(f = fopen(file, "r"))) { *ok = false; return NULL; }
	while ((len = getline(&line, &cap, f)) >= 0) {
		while (len && (line[len - 1] == '\n' || line[len - 1] == '\r')) line[--len] = '\0';
		if (k == vc) {
			char **nv = realloc(v, (size_t)(vc ? vc * 2 : 64) * sizeof *v);

			if (!nv) { *ok = false; break; }
			v = nv;
			vc = vc ? vc * 2 : 64;
		}
		if (!(v[k] = strdup(line))) { *ok = false; break; }
		k++;
	}
	free(line);
	if (ferror(f)) *ok = false;
	fclose(f);
	*n = k;
	return v;
}

/* the lines written back as they were, the first given #EXTM3U if it has
 * none, through a .new renamed over the file */
static bool raw_write(const char *card, const char *name, char *const *lines, int n)
{
	char dir[1024], file[1024], tmp[1100];
	FILE *f;
	int i;
	bool ok;

	snprintf(dir, sizeof dir, "%s/Music", card);
	mkdir(dir, 0755);
	snprintf(dir, sizeof dir, "%s/%s", card, PL_DIR);
	if (mkdir(dir, 0755) && errno != EEXIST) return false;
	if (!find_file(card, name, file, sizeof file) && !file_of(card, name, ".m3u", file, sizeof file))
		return false;
	snprintf(tmp, sizeof tmp, "%s.new", file);
	if (!(f = fopen(tmp, "w"))) return false;
	if (!n || strncmp(lines[0] + (strncmp(lines[0], "\xEF\xBB\xBF", 3) ? 0 : 3), "#EXTM3U", 7))
		fputs("#EXTM3U\n", f);
	for (i = 0; i < n; i++) fprintf(f, "%s\n", lines[i]);
	ok = !ferror(f);
	ok = !fflush(f) && ok;
	ok = !fsync(fileno(f)) && ok;
	ok = !fclose(f) && ok;
	if (!ok || rename(tmp, file)) { unlink(tmp); return false; }
	return true;
}

static int cmp_str(const void *a, const void *b)
{
	return strcmp(*(char *const *)a, *(char *const *)b);
}

static char *const *g_add;   /* qsort has no context: pl_add's list, while it sorts */
static int cmp_add(const void *a, const void *b)
{
	int x = *(const int *)a, y = *(const int *)b, c = strcmp(g_add[x], g_add[y]);

	return c ? c : (x > y) - (x < y);
}

/* The songs kept already are read once and sorted, and the new ones
 * sorted, so adding a genre of thousands to a playlist of thousands is
 * quick (the separate review: each new song read every line, new ones
 * included, about a second for 3000 on a PC, several on the Brick, the
 * screen still) */
int pl_add(const char *card, const char *name, char *const *add, int na)
{
	char **raw, **all, **seen = NULL, path[1024], buf[1100];
	int n, i, k, added = 0, keep, ns = 0, *ord = NULL;
	bool ok, *dup = NULL;

	raw = raw_lines(card, name, &n, &ok);
	if (!ok) { pl_free(raw, n); return -1; }
	if (!(all = calloc((size_t)(n + na + 1), sizeof *all)) ||
	    !(seen = calloc((size_t)n + 1, sizeof *seen)) ||
	    !(ord = calloc((size_t)na + 1, sizeof *ord)) || !(dup = calloc((size_t)na + 1, sizeof *dup))) {
		free(all); free(seen); free(ord); free(dup);
		pl_free(raw, n);
		return -1;
	}
	for (i = 0; i < n; i++) all[i] = raw[i];
	keep = n;
	/* in it already, however it was written */
	for (i = 0; i < n; i++)
		if (pl_resolve(card, raw[i], path, sizeof path) && !(seen[ns++] = strdup(path))) { added = -1; ns--; }
	qsort(seen, (size_t)ns, sizeof *seen, cmp_str);
	/* a song given twice is added once, where it first comes */
	for (i = 0; i < na; i++) ord[i] = i;
	g_add = add;
	qsort(ord, (size_t)na, sizeof *ord, cmp_add);
	g_add = NULL;
	for (k = 1; k < na; k++) if (!strcmp(add[ord[k]], add[ord[k - 1]])) dup[ord[k]] = true;
	for (i = 0; i < na && added >= 0; i++) {
		if (dup[i] || bsearch(&add[i], seen, (size_t)ns, sizeof *seen, cmp_str)) continue;
		if (!strncmp(add[i], "Music/", 6)) snprintf(buf, sizeof buf, "../%s", add[i] + 6);
		else snprintf(buf, sizeof buf, "%s", add[i]);
		if (!(all[keep] = strdup(buf))) { added = -1; break; }
		keep++;
		added++;
	}
	if (added >= 0 && !raw_write(card, name, all, keep)) added = -1;
	for (i = n; i < keep; i++) free(all[i]);
	for (i = 0; i < ns; i++) free(seen[i]);
	free(all); free(seen); free(ord); free(dup);
	pl_free(raw, n);
	return added;
}

bool pl_remove(const char *card, const char *name, int index)
{
	char **raw, path[1024];
	int n, i, song = -1, at = -1, from;
	bool ok;

	raw = raw_lines(card, name, &n, &ok);
	if (!ok || !raw) { pl_free(raw, n); return false; }
	/* the index-th song as pl_read counts them; its #EXTINF line with it */
	for (i = 0; i < n && at < 0; i++)
		if (pl_resolve(card, raw[i], path, sizeof path) && ++song == index) at = i;
	if (at < 0) { pl_free(raw, n); return false; }
	from = at > 0 && !strncmp(raw[at - 1], "#EXTINF", 7) ? at - 1 : at;
	for (i = from; i <= at; i++) free(raw[i]);
	memmove(raw + from, raw + at + 1, (size_t)(n - at - 1) * sizeof *raw);
	n -= at - from + 1;
	ok = raw_write(card, name, raw, n);
	pl_free(raw, n);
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
	if (rename(a, b)) return false;
	/* an .m3u8 of the same name beside the .m3u goes with it */
	{
		struct stat st;

		if (!strcmp(ext, ".m3u") && file_of(card, from, ".m3u8", a, sizeof a) && !stat(a, &st) &&
		    file_of(card, to, ".m3u8", b, sizeof b))
			(void)rename(a, b);
	}
	return true;
}

bool pl_delete(const char *card, const char *name)
{
	char file[1024];
	bool gone = false;
	struct stat st;

	/* both, where a computer left an .m3u and an .m3u8 of one name: the
	 * other came back as the playlist deleted (the separate review) */
	if (file_of(card, name, ".m3u", file, sizeof file) && !stat(file, &st)) gone = !unlink(file);
	if (file_of(card, name, ".m3u8", file, sizeof file) && !stat(file, &st)) gone = !unlink(file) || gone;
	return gone;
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

int pl_follow(const char *card, const pl_move *mv, int n)
{
	char (*names)[PL_NAME] = calloc(PL_MAX, sizeof *names);
	size_t *len = malloc((size_t)(n > 0 ? n : 1) * sizeof *len);
	int i, k, m, count = 0, np;

	if (!names || !len) { free(names); free(len); return 0; }
	for (m = 0; m < n; m++) len[m] = strlen(mv[m].from);
	np = pl_list(card, names, PL_MAX);
	for (i = 0; i < np; i++) {
		char path[1024], to[1024];
		int nl, here = 0;
		bool ok;
		char **raw = raw_lines(card, names[i], &nl, &ok);

		for (k = 0; ok && k < nl; k++) {
			bool moved = false;
			size_t pl;

			if (!pl_resolve(card, raw[k], path, sizeof path)) continue;
			pl = strlen(path);
			for (m = 0; m < n; m++) {
				/* the song itself, or in the folder: capitals aside, as the card has them */
				if (pl < len[m] || (pl > len[m] && path[len[m]] != '/') ||
				    strncasecmp(path, mv[m].from, len[m])) continue;
				if (snprintf(to, sizeof to, "%s%s", mv[m].to, path + len[m]) >= (int)sizeof to) continue;
				memcpy(path, to, strlen(to) + 1);
				pl = strlen(path);
				moved = true;
			}
			if (!moved) continue;
			if (!strncmp(path, "Music/", 6)) {
				if (snprintf(to, sizeof to, "../%s", path + 6) >= (int)sizeof to) continue;
			} else memcpy(to, path, pl + 1);
			{
				char *line = strdup(to);

				if (!line) continue;
				free(raw[k]);
				raw[k] = line;
				here++;
			}
		}
		if (here && raw_write(card, names[i], raw, nl)) count += here;
		pl_free(raw, nl);
	}
	free(names);
	free(len);
	return count;
}
