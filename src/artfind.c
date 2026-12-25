/* SPDX-License-Identifier: GPL-3.0-or-later */
/* See artfind.h. */
#include "artfind.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "net.h"
#include "rajson.h"

#define WORDS_MAX 10

void artfind_whole(char *s)
{
	size_t k = strlen(s), at, need;

	if (!k || (unsigned char)s[k - 1] < 0x80) return;
	for (at = k - 1; at && ((unsigned char)s[at] & 0xC0) == 0x80; at--) { }
	need = (unsigned char)s[at] >= 0xF0 ? 4 : (unsigned char)s[at] >= 0xE0 ? 3 : 2;
	if (k - at < need) s[at] = '\0';
}

/* The next word, spaces between; false at the end. One with no letter or digit
 * in it ("&", "-") says nothing to a search and is passed over. */
static bool next_word(const char **p, char *w, size_t n)
{
	while (**p) {
		size_t k = 0;
		bool says = false;

		while (**p == ' ' || **p == '\t') (*p)++;
		for (; **p && **p != ' ' && **p != '\t'; (*p)++) {
			unsigned char c = (unsigned char)**p;

			if (c >= 0x80 || isalnum(c)) says = true;
			if (k + 1 < n) w[k++] = (char)c;
		}
		w[k] = '\0';
		artfind_whole(w);
		if (says) return true;
	}
	return false;
}

bool artfind_url(bool book, const char *words, char *out, size_t n)
{
	char q[1600] = "", w[64], enc[sizeof q * 3];
	const char *p = words;
	size_t at = 0;
	int nw = 0, k;

	while (nw < WORDS_MAX && next_word(&p, w, sizeof w)) {
		if (book) {
			k = snprintf(q + at, sizeof q - at, "%s%s", nw ? " " : "", w);
		} else {
			char esc[sizeof w * 2];
			size_t e = 0;
			const char *c;

			/* a quoted phrase gives only these two a meaning */
			for (c = w; *c; c++) {
				if (*c == '"' || *c == '\\') esc[e++] = '\\';
				esc[e++] = *c;
			}
			esc[e] = '\0';
			k = snprintf(q + at, sizeof q - at, "%s(release:\"%s\" OR artist:\"%s\")",
			             nw ? " AND " : "", esc, esc);
		}
		if (k < 0 || (size_t)k >= sizeof q - at) return false;
		at += (size_t)k;
		nw++;
	}
	if (!nw) return false;
	net_urlencode(q, enc, sizeof enc);
	k = book ? snprintf(out, n, "https://openlibrary.org/search.json?q=%s"
	                    "&fields=title,author_name,cover_i,first_publish_year&limit=40", enc)
	         : snprintf(out, n, "https://musicbrainz.org/ws/2/release/?query=%s&fmt=json&limit=100", enc);
	return k > 0 && (size_t)k < n;
}

/* "Radiohead, 1995", either half missing */
static void by_line(const char *who, const char *year, char *out, size_t n)
{
	snprintf(out, n, "%s%s%.4s", who, who[0] && year[0] ? ", " : "", year);
}

static int parse_music(jsv root, artfind_item *out, int max)
{
	jsv rels, it = { 0 }, r, v, g;
	int n = 0, i;

	if (!js_member(root, "releases", &rels)) return 0;
	while (n < max && js_next(rels, &it, &r)) {
		char id[64] = "", who[120] = "", year[16] = "";
		artfind_item *o = &out[n];
		const char *c;

		if (!js_member(r, "release-group", &g) || !js_member(g, "id", &v) || !js_str(v, id, sizeof id)) continue;
		/* it goes into an address: an id and nothing else */
		for (c = id; *c && (isxdigit((unsigned char)*c) || *c == '-'); c++) { }
		if (!id[0] || *c) continue;
		memset(o, 0, sizeof *o);
		snprintf(o->url, sizeof o->url, "https://coverartarchive.org/release-group/%s/front-500", id);
		for (i = 0; i < n && strcmp(out[i].url, o->url); i++) { }
		if (i < n) continue;                     /* another pressing of it */
		if (!js_member(r, "title", &v) || !js_str(v, o->title, sizeof o->title)) o->title[0] = '\0';
		if (js_member(r, "artist-credit", &v)) {
			jsv ai = { 0 }, a, nm;

			/* the first credited: enough to tell two records apart */
			if (js_next(v, &ai, &a) && js_member(a, "name", &nm)) (void)js_str(nm, who, sizeof who);
		}
		if (js_member(r, "date", &v)) (void)js_str(v, year, sizeof year);
		by_line(who, year, o->by, sizeof o->by);
		n++;
	}
	return n;
}

static int parse_books(jsv root, artfind_item *out, int max)
{
	jsv docs, it = { 0 }, d, v;
	int n = 0;

	if (!js_member(root, "docs", &docs)) return 0;
	while (n < max && js_next(docs, &it, &d)) {
		char who[120] = "", year[16] = "";
		artfind_item *o = &out[n];
		long id, y;

		if (!js_member(d, "cover_i", &v) || (id = js_int(v)) <= 0) continue;   /* no picture */
		memset(o, 0, sizeof *o);
		/* default=false: a cover that isn't there is a 404, not a blank */
		snprintf(o->url, sizeof o->url, "https://covers.openlibrary.org/b/id/%ld-L.jpg?default=false", id);
		if (!js_member(d, "title", &v) || !js_str(v, o->title, sizeof o->title)) o->title[0] = '\0';
		if (js_member(d, "author_name", &v)) {
			jsv ai = { 0 }, a;

			if (js_next(v, &ai, &a)) (void)js_str(a, who, sizeof who);
		}
		if (js_member(d, "first_publish_year", &v) && (y = js_int(v)) > 0 && y < 10000)
			snprintf(year, sizeof year, "%ld", y);
		by_line(who, year, o->by, sizeof o->by);
		n++;
	}
	return n;
}

int artfind_parse(bool book, const char *json, size_t len, artfind_item *out, int max)
{
	if (!json || !len || max <= 0) return 0;
	return book ? parse_books(js_root(json, len), out, max) : parse_music(js_root(json, len), out, max);
}

bool artfind_plain(const char *in, char *out, size_t n)
{
	size_t len;
	char *at;

	snprintf(out, n, "%s", in);
	len = strlen(out);
	while (len && out[len - 1] == ' ') out[--len] = '\0';
	if (!len || (out[len - 1] != ')' && out[len - 1] != ']')) return false;
	at = strrchr(out, out[len - 1] == ')' ? '(' : '[');
	if (!at || at == out) return false;
	*at = '\0';
	len = strlen(out);
	while (len && out[len - 1] == ' ') out[--len] = '\0';
	return len > 0;
}

static char kind_of(const char *path)
{
	unsigned char b[8];
	FILE *f = fopen(path, "rb");
	size_t got;

	if (!f) return '\0';
	got = fread(b, 1, sizeof b, f);
	fclose(f);
	if (got == 8 && !memcmp(b, "\x89PNG\r\n\x1a\n", 8)) return 'p';
	return got >= 3 && b[0] == 0xFF && b[1] == 0xD8 && b[2] == 0xFF ? 'j' : '\0';
}

char artfind_put(const char *base, const char *src)
{
	char dest[2048], other[2048], tmp[2048], buf[16384], *slash;
	char kind = kind_of(src);
	FILE *in, *out;
	size_t k;
	bool ok = true;

	if (!kind || !base[0]) return '\0';
	if (snprintf(tmp, sizeof tmp, "%s.new", base) >= (int)sizeof tmp - 4) return '\0';
	snprintf(dest, sizeof dest, "%s.%s", base, kind == 'p' ? "png" : "jpg");
	snprintf(other, sizeof other, "%s.%s", base, kind == 'p' ? "jpg" : "png");
	/* the .media folder, which music that never had a cover hasn't got */
	if ((slash = strrchr(tmp, '/'))) { *slash = '\0'; mkdir(tmp, 0755); *slash = '/'; }
	if (!(in = fopen(src, "rb"))) return '\0';
	if (!(out = fopen(tmp, "wb"))) { fclose(in); return '\0'; }
	while ((k = fread(buf, 1, sizeof buf, in)) > 0)
		if (fwrite(buf, 1, k, out) != k) { ok = false; break; }
	ok = !ferror(in) && ok;
	fclose(in);
	ok = fflush(out) == 0 && ok;
	ok = fsync(fileno(out)) == 0 && ok;
	ok = fclose(out) == 0 && ok;
	if (!ok || rename(tmp, dest) != 0) { unlink(tmp); return '\0'; }
	/* A .jpg is looked for first, so an old one left would hide a new .png:
	 * then the change didn't happen, and the new file goes */
	if (unlink(other) != 0 && errno != ENOENT && kind == 'p') { unlink(dest); return '\0'; }
	return kind;
}

bool artfind_clear(const char *base)
{
	static const char *const ext[] = { "jpg", "png" };
	char p[2048];
	bool ok = true;
	int i;

	for (i = 0; i < 2; i++) {
		if (snprintf(p, sizeof p, "%s.%s", base, ext[i]) >= (int)sizeof p) return false;
		if (unlink(p) != 0 && errno != ENOENT) ok = false;
	}
	return ok;
}
