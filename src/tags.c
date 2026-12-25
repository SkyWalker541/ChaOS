/* SPDX-License-Identifier: GPL-3.0-or-later */
/* See tags.h. */
#define _FILE_OFFSET_BITS 64
#include "tags.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stddef.h>
#include <sys/stat.h>
#include <sys/types.h>

/* The most a wanted frame or item is read for; anything longer is cut, and a
 * book's name is never this long */
#define TEXT_MAX 1024

/* ---- text into UTF-8 ------------------------------------------------- */

/* One code point onto `out`, whole or not at all, so a cut name is still
 * valid UTF-8 */
static void put_cp(char *out, size_t n, size_t *k, uint32_t c)
{
	unsigned char b[4];
	size_t len, i;

	if (c < 0x80) { b[0] = (unsigned char)c; len = 1; }
	else if (c < 0x800) { b[0] = (unsigned char)(0xC0 | c >> 6); b[1] = (unsigned char)(0x80 | (c & 63)); len = 2; }
	else if (c < 0x10000) {
		b[0] = (unsigned char)(0xE0 | c >> 12); b[1] = (unsigned char)(0x80 | ((c >> 6) & 63));
		b[2] = (unsigned char)(0x80 | (c & 63)); len = 3;
	} else {
		b[0] = (unsigned char)(0xF0 | c >> 18); b[1] = (unsigned char)(0x80 | ((c >> 12) & 63));
		b[2] = (unsigned char)(0x80 | ((c >> 6) & 63)); b[3] = (unsigned char)(0x80 | (c & 63)); len = 4;
	}
	if (*k + len >= n) return;
	for (i = 0; i < len; i++) out[(*k)++] = (char)b[i];
}

/* UTF-8 as it came, cut at a character's edge when it does not fit */
static void put_utf8(char *out, size_t n, const unsigned char *s, size_t len)
{
	size_t k = 0, i = 0;

	while (i < len && s[i]) {
		size_t c = 1;

		if (s[i] >= 0xF0) c = 4; else if (s[i] >= 0xE0) c = 3; else if (s[i] >= 0xC0) c = 2;
		if (i + c > len || k + c >= n) break;
		memcpy(out + k, s + i, c);
		k += c;
		i += c;
	}
	out[k] = '\0';
}

/* An ID3 text frame's body: its encoding byte, then the text. The first value
 * of several (2.4 separates them with a NUL). */
static void id3_text(const unsigned char *b, size_t len, char *out, size_t n)
{
	size_t k = 0, i = 0;
	int enc;

	out[0] = '\0';
	if (!len) return;
	enc = b[0];
	b++;
	len--;
	if (enc == 3) { put_utf8(out, n, b, len); return; }
	if (enc == 0) {
		for (; i < len && b[i]; i++) put_cp(out, n, &k, b[i]);
	} else if (enc == 1 || enc == 2) {
		int be = enc == 2;

		if (len >= 2 && ((b[0] == 0xFF && b[1] == 0xFE) || (b[0] == 0xFE && b[1] == 0xFF))) {
			be = b[0] == 0xFE;
			i = 2;
		}
		for (; i + 1 < len; i += 2) {
			uint32_t c = be ? (uint32_t)(b[i] << 8 | b[i + 1]) : (uint32_t)(b[i + 1] << 8 | b[i]);

			if (!c) break;
			/* A pair for what lies beyond the first 65,536 */
			if (c >= 0xD800 && c < 0xDC00 && i + 3 < len) {
				uint32_t lo = be ? (uint32_t)(b[i + 2] << 8 | b[i + 3])
				                 : (uint32_t)(b[i + 3] << 8 | b[i + 2]);

				if (lo >= 0xDC00 && lo < 0xE000) {
					c = 0x10000 + ((c - 0xD800) << 10) + (lo - 0xDC00);
					i += 2;
				}
			}
			put_cp(out, n, &k, c);
		}
	}
	out[k] = '\0';
}

/* ---- MP3: ID3v2 at the front ------------------------------------------ */

static uint32_t be32(const unsigned char *b)
{
	return (uint32_t)b[0] << 24 | (uint32_t)b[1] << 16 | (uint32_t)b[2] << 8 | b[3];
}

static uint32_t syncsafe(const unsigned char *b)
{
	return (uint32_t)(b[0] & 127) << 21 | (uint32_t)(b[1] & 127) << 14 |
	       (uint32_t)(b[2] & 127) << 7 | (b[3] & 127);
}

/* ChaOS: the extra fields' text, before they are numbers */
typedef struct { char track[16], disc[16], year_v23[8], year_v24[16]; } id3_more;

/* Which field a frame is, by its name in that version. The year is TYER in
 * 2.3 (TYE in 2.2) and TDRC in 2.4, a date that starts with it. */
static char *id3_field(int v, const unsigned char *id, file_tags *t, id3_more *m, size_t *n)
{
	static const char *const two[] = { "TT2", "TP1", "TAL", "TP2", "TCM", "TCO", "TRK", "TPA", "TYE", "" };
	static const char *const more[] = { "TIT2", "TPE1", "TALB", "TPE2", "TCOM", "TCON", "TRCK", "TPOS", "TYER", "TDRC" };
	char *fields[] = { t->title, t->artist, t->album, t->album_artist, t->composer, t->genre,
	                   m->track, m->disc, m->year_v23, m->year_v24 };
	size_t sizes[] = { sizeof t->title, sizeof t->artist, sizeof t->album, sizeof t->album_artist,
	                   sizeof t->composer, sizeof t->genre, sizeof m->track, sizeof m->disc,
	                   sizeof m->year_v23, sizeof m->year_v24 };
	int i;

	for (i = 0; i < 10; i++)
		if (v == 2 ? (two[i][0] && !memcmp(id, two[i], 3)) : !memcmp(id, more[i], 4)) {
			*n = sizes[i];
			return fields[i];
		}
	return NULL;
}

/* ID3v1's genres by number, which an ID3v2 TCON may give as "(17)" or "17" */
static const char *const v1_genres[] = {
	"Blues", "Classic Rock", "Country", "Dance", "Disco", "Funk", "Grunge", "Hip-Hop", "Jazz",
	"Metal", "New Age", "Oldies", "Other", "Pop", "R&B", "Rap", "Reggae", "Rock", "Techno",
	"Industrial", "Alternative", "Ska", "Death Metal", "Pranks", "Soundtrack", "Euro-Techno",
	"Ambient", "Trip-Hop", "Vocal", "Jazz+Funk", "Fusion", "Trance", "Classical", "Instrumental",
	"Acid", "House", "Game", "Sound Clip", "Gospel", "Noise", "Alternative Rock", "Bass", "Soul",
	"Punk", "Space", "Meditative", "Instrumental Pop", "Instrumental Rock", "Ethnic", "Gothic",
	"Darkwave", "Techno-Industrial", "Electronic", "Pop-Folk", "Eurodance", "Dream",
	"Southern Rock", "Comedy", "Cult", "Gangsta", "Top 40", "Christian Rap", "Pop/Funk", "Jungle",
	"Native American", "Cabaret", "New Wave", "Psychedelic", "Rave", "Showtunes", "Trailer",
	"Lo-Fi", "Tribal", "Acid Punk", "Acid Jazz", "Polka", "Retro", "Musical", "Rock & Roll",
	"Hard Rock",
};

/* A genre as people read it: "(17)", "(17)Rock" or "17" by its name */
static void genre_name(char *g, size_t n)
{
	char *end;
	long k;

	if (g[0] == '(') {
		k = strtol(g + 1, &end, 10);
		if (*end == ')') {
			if (end[1]) { memmove(g, end + 1, strlen(end + 1) + 1); return; }
			if (k >= 0 && k < (long)(sizeof v1_genres / sizeof v1_genres[0]))
				snprintf(g, n, "%s", v1_genres[k]);
			else g[0] = '\0';
			return;
		}
	}
	if (g[0] >= '0' && g[0] <= '9') {
		k = strtol(g, &end, 10);
		if (!*end && k >= 0 && k < (long)(sizeof v1_genres / sizeof v1_genres[0]))
			snprintf(g, n, "%s", v1_genres[k]);
	}
}

/* One ID3v2 tag starting at `at`, filling the fields still empty; where the
 * next one could start in `next`. False when there is no tag there. */
static bool id3_at(FILE *f, off_t at, off_t size, file_tags *t, id3_more *m, off_t *next)
{
	unsigned char h[10], fh[10], body[TEXT_MAX];
	off_t pos, end;
	int v;

	if (fseeko(f, at, SEEK_SET) || fread(h, 1, 10, f) != 10 || memcmp(h, "ID3", 3)) return false;
	v = h[3];
	if (v < 2 || v > 4 || (h[6] | h[7] | h[8] | h[9]) & 0x80) return false;
	end = at + 10 + (off_t)syncsafe(h + 6);
	if (end > size) end = size;
	*next = end;
	pos = at + 10;
	/* An extended header, which 2.3 sizes without its own size field and 2.4
	 * with it. Unsynchronisation, which no book has been seen with, is not
	 * undone: a name with an 0xFF in it would come back with a byte too many. */
	if (v >= 3 && (h[5] & 0x40)) {
		unsigned char e[4];

		if (fread(e, 1, 4, f) != 4) return true;
		pos += v == 4 ? (off_t)syncsafe(e) : 4 + (off_t)be32(e);
		if (fseeko(f, pos, SEEK_SET)) return true;
	}
	for (;;) {
		int hl = v == 2 ? 6 : 10;
		off_t fs;
		char *dst;
		size_t dn = 0;

		if (pos + hl > end || fread(fh, 1, (size_t)hl, f) != (size_t)hl || !fh[0]) break;
		if (v == 2) fs = (off_t)fh[3] << 16 | (off_t)fh[4] << 8 | fh[5];
		/* 2.4 sizes frames syncsafe, but some writers don't: a size whose
		 * top bits are set can only have been meant the 2.3 way */
		else if (v == 4 && !((fh[4] | fh[5] | fh[6] | fh[7]) & 0x80)) fs = (off_t)syncsafe(fh + 4);
		else fs = (off_t)be32(fh + 4);
		pos += hl;
		/* An empty frame, as some taggers leave a URL they never filled: on
		 * past it, where stopping lost every name after it */
		if (fs == 0) continue;
		if (fs < 0 || pos + fs > end) break;
		if (v == 2 ? !memcmp(fh, "PIC", 3) : !memcmp(fh, "APIC", 4)) t->picture = true;
		if ((dst = id3_field(v, fh, t, m, &dn)) && !dst[0]) {
			size_t want = fs > TEXT_MAX ? TEXT_MAX : (size_t)fs;

			if (fread(body, 1, want, f) != want) break;
			id3_text(body, want, dst, dn);
		}
		pos += fs;
		if (fseeko(f, pos, SEEK_SET)) break;
	}
	return true;
}

/* "3/12" or "3": the number before any slash */
static int leading_number(const char *s)
{
	long k = strtol(s, NULL, 10);

	return k > 0 && k < 10000 ? (int)k : 0;
}

/* The tag at the front, and a second straight after it, as some rips carry:
 * an album's artist found only in the second (2026-11-16, 12 files of one
 * album in Eric's old library) */
static bool id3(FILE *f, off_t size, file_tags *t)
{
	off_t next = 0, again;
	id3_more m;

	memset(&m, 0, sizeof m);
	if (!id3_at(f, 0, size, t, &m, &next)) return false;
	if (next + 10 <= size) id3_at(f, next, size, t, &m, &again);
	t->track = leading_number(m.track);
	t->disc = leading_number(m.disc);
	snprintf(t->year, sizeof t->year, "%.4s", m.year_v23[0] ? m.year_v23 : m.year_v24);
	genre_name(t->genre, sizeof t->genre);
	return true;
}

/* ---- ID3v1, at the end of an MP3 ------------------------------------- */

/* One of ID3v1's fixed fields, Latin-1 and padded with spaces or NULs, into
 * `out` if it is still empty */
static void v1_text(const unsigned char *b, size_t len, char *out, size_t n)
{
	size_t k = 0, i, end = 0;

	if (out[0]) return;
	for (i = 0; i < len && b[i]; i++)
		if (b[i] != ' ') end = i + 1;
	for (i = 0; i < end; i++) put_cp(out, n, &k, b[i]);
	out[k] = '\0';
}

/* The last 128 bytes, when they are an ID3v1 tag: title, artist and album, 30
 * bytes each, and ID3v1.1's track number, a NUL where the comment's 29th byte
 * would be and the number after it. Only fields still empty are filled, so a
 * longer ID3v2 name at the front wins. Some rips carry nothing else
 * (2026-12-20, a whole album on the Pixel 2's test card). */
static bool id3v1(FILE *f, off_t size, file_tags *t)
{
	unsigned char b[128];

	if (size < 128 || fseeko(f, size - 128, SEEK_SET) || fread(b, 1, 128, f) != 128 ||
	    memcmp(b, "TAG", 3))
		return false;
	v1_text(b + 3, 30, t->title, sizeof t->title);
	v1_text(b + 33, 30, t->artist, sizeof t->artist);
	v1_text(b + 63, 30, t->album, sizeof t->album);
	if (!t->track && b[125] == 0 && b[126]) t->track = b[126];
	return true;
}

/* ---- M4A, M4B: moov/udta/meta/ilst ----------------------------------- */

/* The atom at `at`, inside [.., end): its type, where its body starts and
 * where it ends. False when there is none, or it runs past `end`. */
static bool atom_at(FILE *f, off_t at, off_t end, char type[5], off_t *body, off_t *stop)
{
	unsigned char b[16];
	uint64_t s;

	if (at + 8 > end || fseeko(f, at, SEEK_SET) || fread(b, 1, 8, f) != 8) return false;
	memcpy(type, b + 4, 4);
	type[4] = '\0';
	s = be32(b);
	*body = at + 8;
	if (s == 1) {
		if (fread(b + 8, 1, 8, f) != 8) return false;
		s = (uint64_t)be32(b + 8) << 32 | be32(b + 12);
		*body = at + 16;
	} else if (s == 0) {
		s = (uint64_t)(end - at);          /* to the end of what holds it */
	}
	if (s < (uint64_t)(*body - at) || s > (uint64_t)(end - at)) return false;
	*stop = at + (off_t)s;
	return true;
}

/* The first child of [from, end) named `want` */
static bool child(FILE *f, off_t from, off_t end, const char *want, off_t *body, off_t *stop)
{
	char type[5];
	int guard = 0;

	while (from < end && guard++ < 4096) {
		if (!atom_at(f, from, end, type, body, stop)) return false;
		if (!strcmp(type, want)) return true;
		from = *stop;
	}
	return false;
}

static bool mp4(FILE *f, off_t size, file_tags *t)
{
	static const char *const items[] = { "\251nam", "\251ART", "\251alb", "aART" };
	char *fields[] = { t->title, t->artist, t->album, t->album_artist };
	char type[5];
	off_t body, stop, ub, ue, mb, me, ib, ie, at;
	unsigned char peek[4];
	int i, guard = 0;

	if (!atom_at(f, 0, size, type, &body, &stop) || strcmp(type, "ftyp")) return false;
	if (!child(f, 0, size, "moov", &body, &stop)) return false;
	if (!child(f, body, stop, "udta", &ub, &ue)) return false;
	if (!child(f, ub, ue, "meta", &mb, &me)) return false;
	/* meta is a full box in an MP4, its children after four bytes of version
	 * and flags; QuickTime's is not, and starts with them */
	if (fseeko(f, mb, SEEK_SET) || fread(peek, 1, 4, f) != 4) return false;
	if (!be32(peek)) mb += 4;
	if (!child(f, mb, me, "ilst", &ib, &ie)) return false;
	for (at = ib; at < ie && guard++ < 4096; at = stop) {
		off_t db, de;
		char dt[5];

		if (!atom_at(f, at, ie, type, &body, &stop)) break;
		if (!strcmp(type, "covr")) { t->picture = true; continue; }
		/* ChaOS: the numbers and the other names (trkn, disk: two bytes
		 * of nothing, then the number and the count; gnre: ID3v1's
		 * number, one more) */
		if (!strcmp(type, "trkn") || !strcmp(type, "disk") || !strcmp(type, "gnre")) {
			unsigned char d[8];

			if (atom_at(f, body, stop, dt, &db, &de) && !strcmp(dt, "data") && de - db >= 8 + 2 &&
			    !fseeko(f, db + 8, SEEK_SET)) {
				size_t got = fread(d, 1, de - db - 8 > 8 ? 8 : (size_t)(de - db - 8), f);

				if (!strcmp(type, "gnre") && got >= 2 && !t->genre[0]) {
					int k = (d[0] << 8 | d[1]) - 1;

					if (k >= 0 && k < (int)(sizeof v1_genres / sizeof v1_genres[0]))
						snprintf(t->genre, sizeof t->genre, "%s", v1_genres[k]);
				} else if (got >= 4) {
					int k = d[2] << 8 | d[3];

					if (!strcmp(type, "trkn") && !t->track) t->track = k;
					if (!strcmp(type, "disk") && !t->disc) t->disc = k;
				}
			}
			continue;
		}
		{
			static const char *const extra[] = { "\251gen", "\251wrt", "\251day" };
			char *ef[] = { t->genre, t->composer, t->year };
			size_t en[] = { sizeof t->genre, sizeof t->composer, sizeof t->year };

			for (i = 0; i < 3; i++) {
				unsigned char text[TEXT_MAX];
				size_t want;

				if (strcmp(type, extra[i]) || ef[i][0]) continue;
				if (!atom_at(f, body, stop, dt, &db, &de) || strcmp(dt, "data") || de - db < 8) break;
				want = de - db - 8 > TEXT_MAX ? TEXT_MAX : (size_t)(de - db - 8);
				if (fseeko(f, db + 8, SEEK_SET) || fread(text, 1, want, f) != want) break;
				put_utf8(ef[i], en[i], text, want);
			}
		}
		for (i = 0; i < 4; i++) {
			unsigned char text[TEXT_MAX];
			size_t want;

			if (strcmp(type, items[i]) || fields[i][0]) continue;
			/* data: four bytes of type, four of locale, then the text */
			if (!atom_at(f, body, stop, dt, &db, &de) || strcmp(dt, "data") || de - db < 8) break;
			want = de - db - 8 > TEXT_MAX ? TEXT_MAX : (size_t)(de - db - 8);
			if (fseeko(f, db + 8, SEEK_SET) || fread(text, 1, want, f) != want) break;
			put_utf8(fields[i], sizeof t->title, text, want);
		}
	}
	return true;
}

/* ---- ChaOS: FLAC, Ogg Vorbis, Opus: Vorbis comments ------------------ */

static uint32_t le32(const unsigned char *b)
{
	return (uint32_t)b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24;
}

/* One comment list, as a FLAC block or an Ogg packet carries it: a vendor
 * string, a count, and that many "KEY=value", each with its length first */
static void vorbis_comments(const unsigned char *b, size_t n, file_tags *t)
{
	size_t at = 0;
	uint32_t count, i;
	char track[16] = "", disc[16] = "", date[16] = "";

	if (n < 8) return;
	at = 4 + le32(b);
	if (at + 4 > n || at < 4) return;
	count = le32(b + at);
	at += 4;
	for (i = 0; i < count && at + 4 <= n; i++) {
		uint32_t len = le32(b + at);
		const unsigned char *c = b + at + 4, *eq;
		static const struct { const char *key; size_t off, size; } keys[] = {
			{ "TITLE", offsetof(file_tags, title), sizeof ((file_tags *)0)->title },
			{ "ARTIST", offsetof(file_tags, artist), sizeof ((file_tags *)0)->artist },
			{ "ALBUM", offsetof(file_tags, album), sizeof ((file_tags *)0)->album },
			{ "ALBUMARTIST", offsetof(file_tags, album_artist), sizeof ((file_tags *)0)->album_artist },
			{ "ALBUM ARTIST", offsetof(file_tags, album_artist), sizeof ((file_tags *)0)->album_artist },
			{ "GENRE", offsetof(file_tags, genre), sizeof ((file_tags *)0)->genre },
			{ "COMPOSER", offsetof(file_tags, composer), sizeof ((file_tags *)0)->composer },
		};
		size_t k, kl;

		at += 4;
		/* a picture's name is seen even when the picture runs past what
		 * was read (Ogg's: they are big, and come in the comments) */
		if (n - at >= 23 && !strncasecmp((const char *)c, "METADATA_BLOCK_PICTURE=", 23))
			t->picture = true;
		if (len > n - at) break;
		at += len;
		if (!(eq = memchr(c, '=', len))) continue;
		kl = (size_t)(eq - c);
		for (k = 0; k < sizeof keys / sizeof keys[0]; k++) {
			char *dst = (char *)t + keys[k].off;

			if (strlen(keys[k].key) == kl && !strncasecmp((const char *)c, keys[k].key, kl) && !dst[0])
				put_utf8(dst, keys[k].size, eq + 1, len - kl - 1);
		}
		if (kl == 11 && !strncasecmp((const char *)c, "TRACKNUMBER", 11) && !track[0])
			put_utf8(track, sizeof track, eq + 1, len - kl - 1);
		if (kl == 10 && !strncasecmp((const char *)c, "DISCNUMBER", 10) && !disc[0])
			put_utf8(disc, sizeof disc, eq + 1, len - kl - 1);
		if (kl == 4 && !strncasecmp((const char *)c, "DATE", 4) && !date[0])
			put_utf8(date, sizeof date, eq + 1, len - kl - 1);
	}
	if (!t->track) t->track = leading_number(track);
	if (!t->disc) t->disc = leading_number(disc);
	if (!t->year[0]) snprintf(t->year, sizeof t->year, "%.4s", date);
}

/* The comments are near the front: FLAC's in a metadata block after the
 * stream's info, Ogg's in the second packet, in the first pages. The first
 * 64 KB are read, and comments a picture pushes past them are left. */
#define VC_READ (64 * 1024)

static bool flac(FILE *f, off_t size, file_tags *t)
{
	unsigned char h[4];
	off_t at = 4;
	int guard = 0;
	bool comments = false;

	if (fseeko(f, 0, SEEK_SET) || fread(h, 1, 4, f) != 4 || memcmp(h, "fLaC", 4)) return false;
	/* every block's header, for a PICTURE (6) after the comments too; only
	 * the comments are read */
	while (guard++ < 256) {
		unsigned char bh[4];
		uint32_t len;
		bool last;

		if (at + 4 > size || fseeko(f, at, SEEK_SET) || fread(bh, 1, 4, f) != 4) break;
		last = bh[0] & 0x80;
		len = (uint32_t)bh[1] << 16 | (uint32_t)bh[2] << 8 | bh[3];
		if ((bh[0] & 0x7F) == 6) t->picture = true;
		if ((bh[0] & 0x7F) == 4 && len <= VC_READ && !comments) {
			unsigned char *b = malloc(len ? len : 1);

			comments = true;
			if (b && fread(b, 1, len, f) == len) vorbis_comments(b, len, t);
			free(b);
		}
		at += 4 + (off_t)len;
		if (last) break;
	}
	return true;
}

static bool ogg(FILE *f, file_tags *t)
{
	unsigned char *b = malloc(VC_READ), *p, *q;
	size_t n, k, pk = 0;
	unsigned char *pkt;

	if (!b) return false;
	if (fseeko(f, 0, SEEK_SET) || (n = fread(b, 1, VC_READ, f)) < 4 || memcmp(b, "OggS", 4)) {
		free(b);
		return false;
	}
	/* The pages' bodies end to end, without their headers, so a packet that
	 * runs from one page into the next reads whole */
	pkt = malloc(n);
	for (p = b; pkt && p + 27 <= b + n && !memcmp(p, "OggS", 4); ) {
		int segs = p[26], i;
		size_t body = 0;

		if (p + 27 + segs > b + n) break;
		for (i = 0; i < segs; i++) body += p[27 + i];
		q = p + 27 + segs;
		if (q + body > b + n) body = (size_t)(b + n - q);
		memcpy(pkt + pk, q, body);
		pk += body;
		p = q + body;
	}
	for (k = 0; pkt && k + 8 <= pk; k++) {
		if (!memcmp(pkt + k, "\x03vorbis", 7)) { vorbis_comments(pkt + k + 7, pk - k - 7, t); break; }
		if (!memcmp(pkt + k, "OpusTags", 8))    { vorbis_comments(pkt + k + 8, pk - k - 8, t); break; }
	}
	free(pkt);
	free(b);
	return true;
}

bool tags_read(const char *path, file_tags *out)
{
	struct stat st;
	FILE *f;
	bool ok;

	memset(out, 0, sizeof *out);
	if (!(f = fopen(path, "rb"))) return false;
	if (fstat(fileno(f), &st) != 0) { fclose(f); return false; }
	/* Small reads: a tag is a few hundred bytes, and the default buffer would
	 * read kilobytes of audio after it for every one */
	setvbuf(f, NULL, _IOFBF, 1024);
	ok = id3(f, st.st_size, out);
	/* An ID3v1 tag at the end fills in behind an ID3v2 one at the front */
	if (ok) id3v1(f, st.st_size, out);
	if (!ok) {
		memset(out, 0, sizeof *out);
		ok = mp4(f, st.st_size, out);
	}
	/* ChaOS: FLAC, Ogg Vorbis and Opus, for Muse Classic */
	if (!ok) { memset(out, 0, sizeof *out); ok = flac(f, st.st_size, out); }
	if (!ok) { memset(out, 0, sizeof *out); ok = ogg(f, out); }
	/* And ID3v1 alone, last, so a FLAC with one tacked on keeps its own */
	if (!ok) {
		memset(out, 0, sizeof *out);
		ok = id3v1(f, st.st_size, out);
		if (!ok) memset(out, 0, sizeof *out);
	}
	out->year[4] = '\0';       /* the year of a date, "2011-01-01" */
	fclose(f);
	return ok;
}
