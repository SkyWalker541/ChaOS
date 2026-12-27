/* SPDX-License-Identifier: GPL-3.0-or-later */
/* See muselib.h. */
#include "muselib.h"
#include "fits.h"
#include "epub.h"

#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

/* What FFmpeg on the device was measured playing, plus the containers those
 * codecs arrive in. An .mp4 is the same container as an .m4a, often with
 * nothing but sound in it; a video in one plays its sound alone. */
static const char *AUDIO[] = {
	"mp3", "m4a", "m4b", "mp4", "aac", "flac", "ogg", "oga", "opus", "wav", NULL
};

bool ml_is_audio(const char *name)
{
	const char *dot = strrchr(name, '.');
	int i;

	/* A dot then a letter is a hidden file (macOS's ._ copies among them),
	 * and a bare ".mp3" no song; ChaOS: but dots then a dot are a title,
	 * "...Baby One More Time.mp3", never found until 2026-12-19 */
	if (!dot || dot == name || (name[0] == '.' && name[1] != '.')) return false;
	for (i = 0; AUDIO[i]; i++)
		if (!strcasecmp(dot + 1, AUDIO[i])) return true;
	return false;
}

/* Whether `s` joins its words with dots or underscores instead of spaces:
 * no space at all, two words or more, and one of them three letters or more,
 * so "Used.To.Be" is words and "R.E.M." is initials */
static bool scene_style(const char *s)
{
	int words = 0, long_words = 0, run = 0;

	if (strchr(s, ' ')) return false;
	for (; ; s++) {
		if (*s && *s != '.' && *s != '_') { run++; continue; }
		if (run) words++;
		if (run >= 3) long_words++;
		run = 0;
		if (!*s) break;
	}
	return words >= 2 && long_words >= 1;
}

/* Spaces for dots and underscores, then one space at a time and none at the
 * ends. True when it changed anything. */
static bool unscene(char *s)
{
	char *r, *w;

	if (!scene_style(s)) return false;
	for (r = s; *r; r++)
		if (*r == '.' || *r == '_') *r = ' ';
	for (r = w = s; *r; r++)
		if (*r != ' ' || (w > s && w[-1] != ' ')) *w++ = *r;
	while (w > s && w[-1] == ' ') w--;
	*w = '\0';
	return true;
}

void ml_clean_words(char *s)
{
	unscene(s);
}

/* A word that only says what format or bitrate a download was */
static bool format_word(const char *w, size_t n)
{
	static const char *const WORDS[] = {
		"mp3", "flac", "aac", "m4a", "ogg", "opus", "wav", "web", "webrip",
		"cd", "cdrip", "vinyl", "kbps", "320kbps", "256kbps", "192kbps",
		"128kbps", "v0", "v2", "16bit", "24bit", "44khz", "48khz", NULL
	};
	int i;

	for (i = 0; WORDS[i]; i++)
		if (strlen(WORDS[i]) == n && !strncasecmp(w, WORDS[i], n)) return true;
	return false;
}

void ml_clean_album(char *s, const char *artist)
{
	char out[128], clean_artist[128];
	const char *p, *word;
	size_t o = 0, al;
	bool first = true;

	if (!unscene(s)) return;
	/* Its artist in front, when that leaves a name behind */
	snprintf(clean_artist, sizeof clean_artist, "%s", artist ? artist : "");
	unscene(clean_artist);
	al = strlen(clean_artist);
	p = s;
	if (al && !strncasecmp(p, clean_artist, al) && !strncmp(p + al, " - ", 3) && p[al + 3])
		p += al + 3;
	/* Word by word, up to a release year, without the format words */
	while (*p) {
		size_t n;

		while (*p == ' ') p++;
		if (!*p) break;
		word = p;
		while (*p && *p != ' ') p++;
		n = (size_t)(p - word);
		if (!first && n == 4 && (word[0] == '1' || word[0] == '2') &&
		    isdigit((unsigned char)word[1]) && isdigit((unsigned char)word[2]) &&
		    isdigit((unsigned char)word[3]) &&
		    (!strncmp(word, "19", 2) || !strncmp(word, "20", 2)))
			break;
		first = false;
		if (format_word(word, n)) continue;
		if (o && o + 1 < sizeof out) out[o++] = ' ';
		if (o + n >= sizeof out) n = sizeof out - o - 1;
		memcpy(out + o, word, n);
		o += n;
	}
	out[o] = '\0';
	/* A trailing lone dash, left where "Artist - " was the whole of it */
	while (o > 0 && (out[o - 1] == '-' || out[o - 1] == ' ')) out[--o] = '\0';
	if (o) snprintf(s, 128, "%s", out);
}

/* A name rather than a number: "1.5.mp3" is not track 1 of something */
static bool has_letter(const char *s)
{
	for (; *s; s++)
		if (isalpha((unsigned char)*s)) return true;
	return false;
}

bool ml_tidy_file(const char *name, char *out, size_t n)
{
	const char *dot = strrchr(name, '.'), *p = name, *q;
	char stem[256], num[8] = "";
	size_t len;
	bool dotted = false;    /* the number joined on by dots or underscores alone */

	if (!dot || dot == name) return false;
	/* The track number, up to three digits, and whatever joined it on */
	while (isdigit((unsigned char)*p)) p++;
	q = p;
	while (*q == ' ' || *q == '-' || *q == '.' || *q == '_') q++;
	if (p > name && p - name <= 3 && q > p && q < dot) {
		snprintf(num, sizeof num, "%.*s ", (int)(p - name), name);
		dotted = strspn(p, "._") == (size_t)(q - p);
		p = q;
	} else {
		p = name;
	}
	len = (size_t)(dot - p);
	if (len >= sizeof stem) return false;
	memcpy(stem, p, len);
	stem[len] = '\0';
	/* A title of one word has nothing to unscene, but "03..Toes" is the same
	 * download as "01..American.Music" and loses its dots the same way */
	if (!unscene(stem) && !(dotted && has_letter(stem))) return false;
	if (!stem[0]) return false;
	if ((size_t)snprintf(out, n, "%s%s%s", num, stem, dot) >= n) return false;
	return strcmp(out, name) != 0;
}

/* ---- a book's names (#103) ---------------------------------------------- */

/* `s` into `out` without the spaces round it */
static void trimmed(char *out, size_t n, const char *s)
{
	size_t len;

	while (*s == ' ') s++;
	len = strlen(s);
	while (len && s[len - 1] == ' ') len--;
	snprintf(out, n, "%.*s", (int)len, s);
}

/* Whether `s` names a book's number: a word "Book", "Volume", "Vol." or
 * "Vol" with a number after it, or "#" and a number */
static bool names_a_number(const char *s)
{
	static const char *const words[] = { "book ", "bk ", "bk. ", "volume ", "vol. ", "vol ", NULL };
	const char *p;
	int i;

	for (p = s; *p; p++) {
		if (p > s && p[-1] != ' ' && p[-1] != ',') continue;      /* a word's start */
		if (p[0] == '#' && isdigit((unsigned char)p[1])) return true;
		for (i = 0; words[i]; i++) {
			size_t k = strlen(words[i]);

			if (!strncasecmp(p, words[i], k) && isdigit((unsigned char)p[k])) return true;
		}
	}
	return false;
}

/* A title without a series or edition at its end: "(Culture book 10)",
 * "[Unabridged]", or ": Dungeon Crawler Carl, Book 3" - the colon only when
 * what follows it names a book's number, so a subtitle stays. Never empty:
 * a title that is nothing but brackets is kept. */
/* A title taken from a folder, up to a bracket that says what the download
 * was - a bitrate, a size, a format, "Unabr", a CD count - or one never
 * closed: "11-22-63  (32 kbps) NMR" is "11-22-63", "The Gunslinger  (NMR"
 * "The Gunslinger" */
static void cut_download(char *s)
{
	static const char *const words[] = {
		"kbps", "kbit", " gb", " mb", "mp3", "m4b", "m4a", "flac", "unabr", " cd", NULL
	};
	char *p, *close, inside[160];
	size_t len;
	int i;

	for (p = s; *p; p++) {
		if (*p != '(' && *p != '[') continue;
		if (p == s) continue;
		close = strchr(p, *p == '(' ? ')' : ']');
		len = close ? (size_t)(close - p - 1) : strlen(p + 1);
		if (len > sizeof inside - 2) len = sizeof inside - 2;
		inside[0] = ' ';
		memcpy(inside + 1, p + 1, len);
		inside[len + 1] = '\0';
		for (i = 0; words[i] && !strcasestr(inside, words[i]); i++) ;
		if (!close || words[i]) {
			while (p > s && p[-1] == ' ') p--;
			*p = '\0';
			return;
		}
	}
}

static void clean_title(char *s, size_t n)
{
	char was[128], *c;
	size_t len;

	snprintf(was, sizeof was, "%s", s);
	len = strlen(s);
	if (len && (s[len - 1] == ')' || s[len - 1] == ']')) {
		char *open = strrchr(s, s[len - 1] == ')' ? '(' : '[');

		if (open && open > s) {
			*open = '\0';
			trimmed(was, sizeof was, s);
			snprintf(s, n, "%s", was);
		}
	}
	if ((c = strstr(s, ": ")) && c > s && names_a_number(c + 2)) *c = '\0';
	if (!s[0]) snprintf(s, n, "%s", was);
}

/* "Banks, Iain M" as "Iain M. Banks", when nothing else could be meant: one
 * comma; before it one word, or a surname with a particle ("Le Guin", "van
 * Vogt"); after it one to three names or initials; no "&", ";" or " and ".
 * Two authors, "Neil Gaiman, Terry Pratchett", have two words before theirs.
 * A lone capital is an initial and gets its full stop. */
static void turn_round(const char *name, char *out, size_t n)
{
	static const char *const particles[] = {
		"le ", "la ", "de ", "di ", "da ", "du ", "del ", "van ", "von ", "der ", "den ", NULL
	};
	const char *comma = strchr(name, ','), *p, *q;
	char last[128], first[128];
	size_t k = 0;
	int words = 1, given = 0, i;
	bool particle = false;

	snprintf(out, n, "%s", name);
	if (!comma || strchr(comma + 1, ',') || strchr(name, '&') || strchr(name, ';') ||
	    strstr(name, " and ") || strstr(name, " And "))
		return;
	snprintf(last, sizeof last, "%.*s", (int)(comma - name), name);
	for (p = last; *p; p++) if (*p == ' ') words++;
	for (i = 0; particles[i]; i++)
		if (!strncasecmp(last, particles[i], strlen(particles[i]))) particle = true;
	if (!last[0] || (words > 1 && !particle)) return;
	for (p = comma + 1; *p == ' '; p++) ;
	while (*p) {
		for (q = p; *q && *q != ' '; q++) ;
		if (++given > 3) return;
		if (k) first[k++] = ' ';
		if (q - p == 1 && isupper((unsigned char)*p)) {
			if (k + 2 >= sizeof first) return;
			first[k++] = *p;
			first[k++] = '.';
		} else {
			if (k + (size_t)(q - p) >= sizeof first) return;
			memcpy(first + k, p, (size_t)(q - p));
			k += (size_t)(q - p);
		}
		for (p = q; *p == ' '; p++) ;
	}
	first[k] = '\0';
	if (!given) return;
	cut_ok(snprintf(out, n, "%s %s", first, last));   /* a name shown */
}

/* Whether `name` is in `folder`, letters and digits alone and capitals
 * aside: "Stephen King" is in "Stephen_King_-_Revival__2015__MP3" */
static bool folder_names(const char *folder, const char *name)
{
	char f[256], s[128];
	size_t i, k;

	for (i = k = 0; folder[i] && k + 1 < sizeof f; i++)
		if (isalnum((unsigned char)folder[i]) || (unsigned char)folder[i] >= 0x80)
			f[k++] = (char)tolower((unsigned char)folder[i]);
	f[k] = '\0';
	for (i = k = 0; name[i] && k + 1 < sizeof s; i++)
		if (isalnum((unsigned char)name[i]) || (unsigned char)name[i] >= 0x80)
			s[k++] = (char)tolower((unsigned char)name[i]);
	s[k] = '\0';
	return k && strstr(f, s);
}

/* Past a release group's tag at the front of a folder's name, a short word
 * and a dash with no space before it: "NMR- Stephen King - ..." */
static const char *past_group(const char *folder)
{
	const char *p = folder;

	while (isalnum((unsigned char)*p)) p++;
	return p - folder >= 2 && p - folder <= 8 && p[0] == '-' && p[1] == ' ' ? p + 2 : folder;
}

void ml_book_name(const char *folder, const char *author_folder, const file_tags *t,
                  int files, ml_book_names *out)
{
	char author[128] = "", title[128] = "", tag[128], artist[128] = "";
	const char *d, *last;

	folder = past_group(folder);
	last = folder;

	/* Who wrote it: a folder filed under, the tags, then a guess. Of the
	 * tags, the album artist, unless it and the artist name two people and
	 * the book's folder names the artist alone: a narrator is put in either
	 * ("Revival", album artist David Nathan, artist Stephen King, in
	 * "Stephen_King_-_Revival"), and the folder is the one other witness */
	if (author_folder && author_folder[0]) trimmed(author, sizeof author, author_folder);
	if (!author[0] && t) {
		trimmed(author, sizeof author, t->album_artist);
		trimmed(artist, sizeof artist, t->artist);
		if (!author[0] || (artist[0] && strcasecmp(author, artist) && folder_names(folder, artist) &&
		                   !folder_names(folder, author)))
			snprintf(author, sizeof author, "%s", artist);
	}
	if (!author[0] && !author_folder && (d = strstr(folder, " - ")))
		snprintf(author, sizeof author, "%.*s", (int)(d - folder), folder);

	/* What it is called: the album, a lone file's title, the folder */
	if (t) trimmed(title, sizeof title, t->album);
	if (!title[0] && t && files == 1) trimmed(title, sizeof title, t->title);
	if (!title[0]) {
		for (d = folder; (d = strstr(d, " - ")); d += 3) last = d + 3;
		trimmed(tag, sizeof tag, last);
		cut_download(tag);
		snprintf(title, sizeof title, "%s", tag[0] ? tag : folder);
	}
	clean_title(title, sizeof title);

	snprintf(out->title, sizeof out->title, "%s", title);
	turn_round(author, out->author, sizeof out->author);
	snprintf(out->sort, sizeof out->sort, "%s", author);
}

bool ml_book_series(const char *folder, char *out, size_t n)
{
	const char *start = strstr(folder, " - "), *end;
	char part[128];
	size_t i, k;

	/* Each part between the first " - " and the last, the first naming a
	 * book's number */
	for (; start && (end = strstr(start + 3, " - ")); start = end) {
		const char *p = start + 3;
		size_t len = (size_t)(end - p);

		if (len >= sizeof part) continue;
		for (i = k = 0; i < len; i++) {
			bool letter_before = i > 0 && isalnum((unsigned char)p[i - 1]);
			bool letter_after = i + 1 < len && isalnum((unsigned char)p[i + 1]);

			/* quotes round a name go; an apostrophe in a word stays */
			if ((p[i] == '\'' || p[i] == '"') && !(letter_before && letter_after)) continue;
			part[k++] = p[i];
		}
		part[k] = '\0';
		if (!names_a_number(part)) continue;
		trimmed(out, n, part);
		return out[0] != '\0';
	}
	return false;
}

/* Past a leading The, A or An */
static const char *past_article(const char *s)
{
	if (!strncasecmp(s, "the ", 4)) return s + 4;
	if (!strncasecmp(s, "an ", 3)) return s + 3;
	if (!strncasecmp(s, "a ", 2)) return s + 2;
	return s;
}

static bool is_gap(char c)
{
	return c == ' ' || c == '-' || c == '_' || c == '.' || c == ':' || c == ',';
}

const char *ml_drop_title(const char *name, const char *title, char *out, size_t n)
{
	const char *a = past_article(name), *b = past_article(title);
	size_t k = strlen(b);

	if (!k || strncasecmp(a, b, k)) return name;
	a += k;
	/* "The Hobbitses" is not "The Hobbit" and more */
	if (*a && !is_gap(*a)) return name;
	while (is_gap(*a)) a++;
	if (!*a) return name;
	snprintf(out, n, "%s", a);
	return out;
}

static const char *after_number(const char *file, const char *dot);

const char *ml_book_label(const char *name, const char *path, const char *title, char *out, size_t n)
{
	const char *got = ml_drop_title(name, title, out, n), *file, *dot, *start, *end;

	if (got != name || strcasecmp(past_article(name), past_article(title))) return got;
	/* Nothing but the book's title, "001 Revival.mp3" in "Revival": the
	 * number its file starts with, and any disc's with it ("1-03") */
	file = strrchr(path, '/') ? strrchr(path, '/') + 1 : path;
	dot = strrchr(file, '.');
	start = after_number(file, dot);
	if (start == file) return name;
	for (end = start; end > file && strchr(" -._", end[-1]); end--) ;
	if ((size_t)snprintf(out, n, "%.*s", (int)(end - file), file) >= n) return name;
	return out;
}

bool ml_tidy_folder(const char *name, const char *artist, char *out, size_t n)
{
	char s[128];

	if (strlen(name) >= sizeof s) return false;
	snprintf(s, sizeof s, "%s", name);
	ml_clean_album(s, artist);
	if (!s[0] || !strcmp(s, name)) return false;
	return (size_t)snprintf(out, n, "%s", s) < n;
}

/* Where a name starts after its track number: "03 ", "03 - ", "03. ", "3-",
 * and a disc and a track, "1-03 " - a number and its punctuation, but only
 * when a name follows: a track CALLED "1979" keeps its name. So does one
 * called "1-800-273-8255", where a dash between two numbers is part of it:
 * that read as track 1 and showed "800-273-8255". `file` itself when there
 * is no number. */
static const char *after_number(const char *file, const char *dot)
{
	const char *p = file, *q;

	while (isdigit((unsigned char)*p)) p++;
	if (p == file || p - file > 3) return file;
	if (*p == '-' && isdigit((unsigned char)p[1])) {
		/* The disc's number, then the track's, then a space or the like */
		for (q = p + 1; isdigit((unsigned char)*q); q++) ;
		if (q - p - 1 > 3 || (*q != ' ' && *q != '.' && *q != '_')) return file;
		p = q;
	}
	for (q = p; *q == ' ' || *q == '-' || *q == '.' || *q == '_'; q++) ;
	return q > p && *q && q != dot ? q : file;
}

void ml_track_name(const char *file, char *out, int n)
{
	ml_track_name_in(file, 0, out, n);
}

void ml_track_name_in(const char *file, size_t shared, char *out, int n)
{
	const char *dot = strrchr(file, '.'), *p = after_number(file, dot);
	int len;

	/* The shared part, and then a number it may have had in front of it:
	 * "Weezer - 04 - Buddy Holly" is "04 - Buddy Holly" and then a title. */
	if (shared && dot && p + shared < dot) {
		p += shared;
		while (*p == ' ') p++;       /* "Title -  D01": a second space of its own */
		p = after_number(p, dot);
	}
	len = dot && dot > p ? (int)(dot - p) : (int)strlen(p);
	if (len >= n) len = n - 1;
	memcpy(out, p, (size_t)len);
	out[len] = '\0';
	ml_clean_words(out);
}

/* Anything to read in a name: a letter, or a byte of one outside ASCII */
static bool has_word(const char *s, const char *end)
{
	for (; s < end; s++)
		if (isalpha((unsigned char)*s) || (unsigned char)*s >= 0x80) return true;
	return false;
}

size_t ml_shared_prefix(const char *const *files, int n)
{
	const char *first, *dot0;
	size_t same, cut = 0, k;
	int i;

	if (n < 2) return 0;
	dot0 = strrchr(files[0], '.');
	first = after_number(files[0], dot0);
	same = dot0 && dot0 > first ? (size_t)(dot0 - first) : strlen(first);
	/* As far as every name agrees, after its own number */
	for (i = 1; i < n && same; i++) {
		const char *dot = strrchr(files[i], '.'), *p = after_number(files[i], dot);
		size_t len = dot && dot > p ? (size_t)(dot - p) : strlen(p);

		for (k = 0; k < same && k < len && first[k] == p[k]; k++) ;
		same = k;
	}
	/* Back to the last " - " in it, which is where a name's parts divide */
	for (k = 0; k + 3 <= same; k++)
		if (!strncmp(first + k, " - ", 3)) cut = k + 3;
	if (!cut) return 0;
	/* And none for an album where a name would be left with only a number:
	 * "The Test Book - 01" is a better name than "01" */
	for (i = 0; i < n; i++) {
		const char *dot = strrchr(files[i], '.'), *p = after_number(files[i], dot);
		const char *end = dot && dot > p ? dot : p + strlen(p);

		if (!has_word(p + cut, end)) return 0;
	}
	return cut;
}

bool ml_tidy_file_in(const char *name, size_t shared, char *out, size_t n)
{
	const char *dot = strrchr(name, '.'), *p = after_number(name, dot), *rest;
	char cut[256];

	if (!shared || !dot || p + shared >= dot) return ml_tidy_file(name, out, n);
	/* Not the spaces after the cut: "Title -  D01.01.mp3" has a second of its
	 * own, which would start the name and keep its dots */
	for (rest = p + shared; *rest == ' '; rest++) ;
	if (rest >= dot) return ml_tidy_file(name, out, n);
	/* The file's own number and whatever joined it on stay as they are, so
	 * "07 - The Zombies - Changes.mp3" is "07 - Changes.mp3"; then the rest
	 * of the tidying, if it wants any. */
	if ((size_t)snprintf(cut, sizeof cut, "%.*s%s", (int)(p - name), name, rest) >= sizeof cut)
		return false;
	if (ml_tidy_file(cut, out, n)) return true;
	return (size_t)snprintf(out, n, "%s", cut) < n;
}

void ml_fix_case(char *s)
{
	bool upper = false, lower = false, start = true;
	char *p;

	for (p = s; *p; p++) {
		if (isupper((unsigned char)*p)) upper = true;
		if (islower((unsigned char)*p)) lower = true;
	}
	if (!lower) return;
	if (!upper) {
		for (p = s; *p; p++) {
			if (start && islower((unsigned char)*p)) *p = (char)toupper((unsigned char)*p);
			start = *p == ' ' || *p == '(' || *p == '[' || *p == '"';
		}
		return;
	}
	if (islower((unsigned char)s[0])) s[0] = (char)toupper((unsigned char)s[0]);
}

bool ml_safe_name(const char *in, char *out, size_t n)
{
	size_t k = 0;
	const unsigned char *p;

	if (!n) return false;
	for (p = (const unsigned char *)in; *p; p++) {
		const char *put;
		char one[2] = { (char)*p, '\0' };

		if (*p < 0x20 || *p == 0x7f || strchr("?*<>|", *p)) continue;
		put = *p == '/' || *p == '\\' ? "-" : *p == ':' ? " -" : *p == '"' ? "'" : one;
		for (; *put; put++) {
			if (*put == ' ' && (k == 0 || out[k - 1] == ' ')) continue;
			if (k + 1 >= n) { out[k] = '\0'; return false; }
			out[k++] = *put;
		}
	}
	while (k && (out[k - 1] == ' ' || out[k - 1] == '.')) k--;
	out[k] = '\0';
	{
		size_t lead = 0;

		while (out[lead] == '.' || out[lead] == ' ') lead++;
		if (lead) memmove(out, out + lead, k - lead + 1);
	}
	return out[0] != '\0';
}

bool ml_tag_file_name(int track, const char *title, const char *ext, char *out, size_t n)
{
	char t[256], safe[256];

	snprintf(t, sizeof t, "%s", title);
	ml_fix_case(t);
	if (!ml_safe_name(t, safe, sizeof safe)) return false;
	if (track > 0) return (size_t)snprintf(out, n, "%02d - %s%s", track, safe, ext) < n;
	return (size_t)snprintf(out, n, "%s%s", safe, ext) < n;
}

/* A word at the end of `s` (after a space, a dash or a bracket), "Disc 1"
 * style with its number when `numbered`: its length with what joins it on, 0
 * when it isn't there */
static size_t tail_word(const char *s, size_t len, const char *word, bool numbered)
{
	size_t w = strlen(word), end = len, i;

	if (end && (s[end - 1] == ')' || s[end - 1] == ']')) end--;
	i = end;
	if (numbered) {
		while (i && isdigit((unsigned char)s[i - 1])) i--;
		if (i == end) return 0;
		while (i && s[i - 1] == ' ') i--;
	}
	if (i < w || strncasecmp(s + i - w, word, w)) return 0;
	i -= w;
	if (i && isalnum((unsigned char)s[i - 1])) return 0;
	while (i && (s[i - 1] == ' ' || s[i - 1] == '-' || s[i - 1] == '(' || s[i - 1] == '[')) i--;
	return i ? len - i : 0;
}

bool ml_tag_album_name(const char *album, char *out, size_t n)
{
	static const struct { const char *word; bool numbered; } tails[] = {
		{ "Disc", true }, { "Disk", true }, { "CD", true }, { "CDM", false }, { "CDS", false },
	};
	char a[256];
	size_t len, cut, k;

	snprintf(a, sizeof a, "%s", album);
	len = strlen(a);
	for (k = 0; k < sizeof tails / sizeof tails[0]; k++)
		if ((cut = tail_word(a, len, tails[k].word, tails[k].numbered))) {
			len -= cut;
			a[len] = '\0';
			break;
		}
	return ml_safe_name(a, out, n);
}

/* How much of a path is its folder: "A/B/c.mp3" is 3, "c.mp3" is 0. */
static size_t dir_len(const char *path)
{
	const char *s = strrchr(path, '/');

	return s ? (size_t)(s - path) : 0;
}

int ml_album_of(const ml_lib *l, const char *track)
{
	size_t n;
	int i;

	if (!track || !track[0]) return -1;
	n = dir_len(track);
	for (i = 0; i < l->nalbums; i++) {
		const ml_album *al = &l->albums[i];
		const char *p;

		if (al->n <= 0) continue;
		p = l->tracks[al->first].path;
		/* ChaOS: Singles' albums share a folder: by the song itself */
		if (al->singles) {
			int k;

			if (dir_len(p) != n || strncmp(p, track, n)) continue;
			for (k = 0; k < al->n; k++)
				if (!strcmp(l->tracks[al->first + k].path, track)) return i;
			continue;
		}
		/* A book to read is its one file (#110), and a folder of them is
		 * not one album */
		if (al->text) {
			if (!strcmp(p, track)) return i;
			continue;
		}
		/* A read-along book's files are anywhere inside its EPUB: the
		 * EPUB's path and a slash */
		if (al->read_along) {
			const char *end = strchr(p + al->folder + 1, '/');

			if (end && !strncmp(p, track, (size_t)(end - p) + 1)) return i;
			continue;
		}
		/* The same length first: "Pixies/Doolittle" is a prefix of
		 * "Pixies/Doolittle (Deluxe)", and they are two albums. */
		if (dir_len(p) == n && !strncmp(p, track, n)) return i;
	}
	return -1;
}

void ml_cover_base(const char *root, const ml_lib *l, int al, char *out, size_t n)
{
	const char *p;
	size_t d, cut;

	out[0] = '\0';
	if (al < 0 || al >= l->nalbums || l->albums[al].n <= 0) return;
	p = l->tracks[l->albums[al].first].path;
	if (l->albums[al].tagged) {             /* its first pictured song's own (ChaOS) */
		if (l->albums[al].cover > 0 && l->albums[al].cover < l->albums[al].n)
			p = l->tracks[l->albums[al].first + l->albums[al].cover].path;
		const char *f = strrchr(p, '/');

		snprintf(out, n, "%s/%.*s/.media/%s", root, (int)(f ? f - p : 0), p, f ? f + 1 : p);
		return;
	}
	d = l->albums[al].folder;               /* "Radiohead/The Bends" */
	for (cut = d; cut > 0 && p[cut - 1] != '/'; cut--) { }
	/* p[0..cut) is the parent with its slash, p[cut..d) the album's name. */
	snprintf(out, n, "%s/%.*s.media/%.*s", root, (int)cut, p,
	         (int)(d - cut), p + cut);
}

/* ---- a small growable list of names, sorted ------------------------------- */

typedef struct { char **v; int n, cap; } names;

static void names_add(names *l, const char *s)
{
	if (l->n == l->cap) {
		int cap = l->cap ? l->cap * 2 : 32;
		char **v = realloc(l->v, sizeof *v * (size_t)cap);

		if (!v) return;
		l->v = v;
		l->cap = cap;
	}
	l->v[l->n] = strdup(s);
	if (l->v[l->n]) l->n++;
}

static int cmp_name(const void *a, const void *b)
{
	return strcasecmp(*(char *const *)a, *(char *const *)b);
}

static void names_free(names *l)
{
	int i;

	for (i = 0; i < l->n; i++) free(l->v[i]);
	free(l->v);
	memset(l, 0, sizeof *l);
}

/* The subfolders, the audio files and the EPUBs in `dir`, each sorted, each
 * NULL when not wanted. Dot entries are skipped: macOS leaves AppleDouble
 * files beside every copied track, and they carry the track's own extension. */
static void list_dir(const char *dir, names *dirs, names *files, names *epubs)
{
	DIR *d = opendir(dir);
	struct dirent *e;

	if (!d) return;
	while ((e = readdir(d))) {
		char full[LIB_PATH * 2];
		struct stat st;
		bool is_dir, is_reg;

		/* ChaOS: a folder starting with a dot is hidden (.media, .Trashes,
		 * .Spotlight-V100) and so is macOS's ._ beside each file; a song
		 * whose name starts with dots is a song ("...Baby One More Time":
		 * skipped, never found, the maintainer's card, 2026-12-19) */
		if (e->d_name[0] == '.' &&
		    (e->d_name[1] == '\0' || e->d_name[1] == '_' || !strcmp(e->d_name, "..") ||
		     !ml_is_audio(e->d_name)))
			continue;
		if (snprintf(full, sizeof full, "%s/%s", dir, e->d_name) >= (int)sizeof full)
			continue;
		/* The listing says what each entry is, on the card's exFAT and FAT32
		 * as on ext4, and a stat is asked only when it does not. It was asked
		 * for every entry: 33,000 songs were 36,300 stats before the first
		 * frame, and on exFAT each one looks its name up in the folder again.
		 * Flintz's card took about ten seconds to start (2026-11-22). A link
		 * is stat'ed, since only its target says which it is. */
#ifdef DT_DIR
		if (e->d_type == DT_DIR || e->d_type == DT_REG) {
			is_dir = e->d_type == DT_DIR;
			is_reg = e->d_type == DT_REG;
		} else
#endif
		{
			if (stat(full, &st) != 0) continue;
			is_dir = S_ISDIR(st.st_mode);
			is_reg = S_ISREG(st.st_mode);
		}
		if (is_dir) { if (dirs && e->d_name[0] != '.') names_add(dirs, e->d_name); }
		else if (files && ml_is_audio(e->d_name)) names_add(files, e->d_name);
		/* a file: the listing's word for it, or stat's (TortOS asked stat
		 * alone; with the listing's word st is never filled in) */
		else if (epubs && is_reg && strrchr(e->d_name, '.') &&
		         !strcasecmp(strrchr(e->d_name, '.'), ".epub"))
			names_add(epubs, e->d_name);
	}
	closedir(d);
	/* Not with nothing found: an empty list's v is NULL, which qsort may not
	 * be given even for no items (glibc's UBSan says so; macOS's didn't) */
	if (dirs && dirs->n > 0)   qsort(dirs->v, (size_t)dirs->n, sizeof *dirs->v, cmp_name);
	if (files && files->n > 0) qsort(files->v, (size_t)files->n, sizeof *files->v, cmp_name);
	if (epubs && epubs->n > 0) qsort(epubs->v, (size_t)epubs->n, sizeof *epubs->v, cmp_name);
}

/* ---- the library ---------------------------------------------------------- */

static bool grow(void **v, int n, int *cap, size_t sz)
{
	void *p;
	int c;

	if (n < *cap) return true;
	c = *cap ? *cap * 2 : 64;
	p = realloc(*v, sz * (size_t)c);
	if (!p) return false;
	*v = p;
	*cap = c;
	return true;
}

/* How far each array has grown, across the folders one library is read from. */
typedef struct { int a, t, r; } caps_t;

/* One album: `rel` is its folder relative to the root, and `files` are
 * relative to that - a read-along book's "Book.epub/OEBPS/Audio/00001.mp4",
 * named by the last part. */
static void add_album(ml_lib *l, int *acap, int *tcap, bool book, bool read_along,
                      const char *rel, const char *name, const names *files)
{
	const char **base;
	ml_album *al;
	size_t shared;
	int i;

	if (files->n == 0) return;
	/* zeroed: GCC can't see the loop below fills it before it is read */
	if (!(base = calloc((size_t)files->n, sizeof *base))) return;
	if (!grow((void **)&l->albums, l->nalbums, acap, sizeof *l->albums)) { free(base); return; }
	al = &l->albums[l->nalbums++];
	snprintf(al->name, sizeof al->name, "%s", name);
	al->book = book;
	al->singles = false;
	al->tagged = false;
	al->cover = 0;
	al->read_along = read_along;
	al->text = false;
	al->folder = (int)strlen(rel);
	al->first = l->ntracks;
	al->n = 0;
	for (i = 0; i < files->n; i++)
		base[i] = strrchr(files->v[i], '/') ? strrchr(files->v[i], '/') + 1 : files->v[i];
	/* Whatever every file starts with, left off all of them (#93) */
	shared = ml_shared_prefix(base, files->n);
	for (i = 0; i < files->n; i++) {
		ml_track *t;

		if (!grow((void **)&l->tracks, l->ntracks, tcap, sizeof *l->tracks)) break;
		t = &l->tracks[l->ntracks];
		if (snprintf(t->path, sizeof t->path, "%s/%s", rel, files->v[i])
		    >= (int)sizeof t->path)
			continue;
		ml_track_name_in(base[i], shared, t->name, sizeof t->name);
		l->ntracks++;
		al->n++;
	}
	free(base);
}

/* A book to read (#110): the EPUB `file` in the folder `rel`, as an album of
 * one track, the EPUB, called by its file's name until whoever shows it has
 * read the one inside. Its `folder` is the EPUB's whole path, which is what
 * keeps one book's place, names and cover apart from the next one's. */
static void add_text_book(ml_lib *l, int *acap, int *tcap, const char *rel, const char *file)
{
	ml_album *al;
	ml_track *t;
	const char *dot = strrchr(file, '.');

	if (!grow((void **)&l->tracks, l->ntracks, tcap, sizeof *l->tracks)) return;
	t = &l->tracks[l->ntracks];
	if (snprintf(t->path, sizeof t->path, "%s/%s", rel, file) >= (int)sizeof t->path) return;
	if (!grow((void **)&l->albums, l->nalbums, acap, sizeof *l->albums)) return;
	snprintf(t->name, sizeof t->name, "%.*s", dot ? (int)(dot - file) : (int)strlen(file), file);
	al = &l->albums[l->nalbums++];
	memset(al, 0, sizeof *al);
	snprintf(al->name, sizeof al->name, "%s", t->name);
	al->book = true;
	al->text = true;
	al->folder = (int)strlen(t->path);
	al->first = l->ntracks++;
	al->n = 1;
}

/* A read-along book (#102): the first of a book's folder's EPUBs, by name,
 * that opens and has media overlays and audio, stored. Its audio files into `parts`,
 * as "<the EPUB>/<the file inside it>" in name order. Storyteller names the
 * files it writes in the order they play ("00001-00001.mp4", "00001-00002.mp4",
 * then "00002-00001.mp4" for the audiobook's second file), so name order is
 * play order, as it is for a folder of files; the manifest's order is not,
 * Storyteller adding them all at once. False when no EPUB there is one. */
static bool read_along_parts(const char *dir, const names *epubs, names *parts)
{
	int i, k;

	for (i = 0; i < epubs->n; i++) {
		char path[LIB_PATH * 2], part[LIB_PATH];
		bool timed = false;
		epub_book b;
		epub *e;

		snprintf(path, sizeof path, "%s/%s", dir, epubs->v[i]);
		if (!(e = epub_open(path))) continue;
		if (!epub_book_read(e, &b)) { epub_close(e); continue; }
		for (k = 0; k < b.nchapters && !timed; k++) timed = b.chapters[k].overlay[0] != '\0';
		/* And its audio stored as it is, which Muse plays where it sits in
		 * the EPUB. One that packs any of it is not a book here: nothing
		 * unpacks it (Eric, 2026-11-24), and half a book is none. */
		for (k = 0; timed && k < b.naudio; k++) {
			long long at, size;
			bool stored;

			if (!epub_where(e, b.audio[k], &at, &size, &stored) || !stored) timed = false;
		}
		for (k = 0; timed && k < b.naudio; k++)
			if (snprintf(part, sizeof part, "%s/%s", epubs->v[i], b.audio[k]) < (int)sizeof part)
				names_add(parts, part);
		epub_book_free(&b);
		epub_close(e);
		if (parts->n) {
			qsort(parts->v, (size_t)parts->n, sizeof *parts->v, cmp_name);
			return true;
		}
	}
	return false;
}

bool ml_read_along_in(const char *dir)
{
	names epubs = { 0 }, parts = { 0 };
	bool found;

	list_dir(dir, NULL, NULL, &epubs);
	found = epubs.n && read_along_parts(dir, &epubs, &parts);
	names_free(&epubs);
	names_free(&parts);
	return found;
}

/* A book's or an album's folder, `dir` on the card and `rel` in the library:
 * its audio files, or a read-along book's when it is one */
static void add_folder(ml_lib *l, caps_t *c, bool book, const char *dir, const char *rel,
                       const char *name, const names *files, const names *epubs)
{
	names parts = { 0 };

	if (book && epubs->n && read_along_parts(dir, epubs, &parts))
		add_album(l, &c->a, &c->t, book, true, rel, name, &parts);
	else
		add_album(l, &c->a, &c->t, book, false, rel, name, files);
	names_free(&parts);
}

/* `root` into `out`, after whatever is there already. Paths are `prefix/` and
 * then relative to `root`, or relative to it when `prefix` is empty. */
static bool scan_into(ml_lib *out, caps_t *c, const char *root, const char *prefix,
                      bool book)
{
	names top = { 0 };
	int i;
	struct stat st;

	if (stat(root, &st) != 0 || !S_ISDIR(st.st_mode)) return false;

	list_dir(root, &top, NULL, NULL);
	for (i = 0; i < top.n; i++) {
		char dir[LIB_PATH * 2];
		names sub = { 0 }, files = { 0 }, epubs = { 0 };
		ml_artist *ar;
		int j, before = out->nalbums;

		char top_rel[LIB_PATH];

		snprintf(dir, sizeof dir, "%s/%s", root, top.v[i]);
		list_dir(dir, &sub, &files, book ? &epubs : NULL);
		if (prefix[0]) snprintf(top_rel, sizeof top_rel, "%s/%s", prefix, top.v[i]);
		else           snprintf(top_rel, sizeof top_rel, "%s", top.v[i]);

		/* Music/<name>/<tracks>: its own artist, one album of the same name. */
		add_folder(out, c, book, dir, top_rel, top.v[i], &files, &epubs);
		if (!book && out->nalbums > before && !strcmp(top.v[i], ML_SINGLES))
			out->albums[before].singles = true;
		for (j = 0; j < sub.n; j++) {
			char adir[LIB_PATH * 2], rel[LIB_PATH];
			names tracks = { 0 }, inner = { 0 };

			/* an album whose path won't fit couldn't be played from it */
			if (!fits(snprintf(adir, sizeof adir, "%s/%s", dir, sub.v[j]), sizeof adir) ||
			    !fits(snprintf(rel, sizeof rel, "%s/%s", top_rel, sub.v[j]), sizeof rel))
				continue;
			list_dir(adir, NULL, &tracks, book ? &inner : NULL);
			add_folder(out, c, book, adir, rel, sub.v[j], &tracks, &inner);
			names_free(&tracks);
			names_free(&inner);
		}
		names_free(&sub);
		names_free(&files);
		names_free(&epubs);

		if (out->nalbums == before) continue;          /* nothing to play */
		if (!grow((void **)&out->artists, out->nartists, &c->r, sizeof *out->artists))
			break;
		ar = &out->artists[out->nartists++];
		snprintf(ar->name, sizeof ar->name, "%s", top.v[i]);
		/* The shelf's names, the folders' untouched: an album's loses its
		 * artist in front, which only the folder's own name still has */
		for (j = before; j < out->nalbums; j++)
			if (strcmp(out->albums[j].name, top.v[i]))
				ml_clean_album(out->albums[j].name, top.v[i]);
			else
				ml_clean_album(out->albums[j].name, NULL);
		ml_clean_words(ar->name);
		ar->first = before;
		ar->n = out->nalbums - before;
		ar->book = book;
	}
	names_free(&top);
	return true;
}

bool ml_scan(const char *root, ml_lib *out)
{
	caps_t c = { 0 };

	memset(out, 0, sizeof *out);
	return scan_into(out, &c, root, "", false);
}

/* Every EPUB in `dir` and the folders in it, `depth` more levels down, each a
 * book to read, `rel` being `dir` in the library. None is opened. */
static void add_text_books(ml_lib *l, caps_t *c, const char *dir, const char *rel, int depth)
{
	names sub = { 0 }, epubs = { 0 };
	int i;

	list_dir(dir, depth > 0 ? &sub : NULL, NULL, &epubs);
	for (i = 0; i < epubs.n; i++) add_text_book(l, &c->a, &c->t, rel, epubs.v[i]);
	for (i = 0; i < sub.n; i++) {
		char d[LIB_PATH * 2], r[LIB_PATH];

		if (snprintf(d, sizeof d, "%s/%s", dir, sub.v[i]) >= (int)sizeof d ||
		    snprintf(r, sizeof r, "%s/%s", rel, sub.v[i]) >= (int)sizeof r)
			continue;
		add_text_books(l, c, d, r, depth - 1);
	}
	names_free(&sub);
	names_free(&epubs);
}

/* Books (#110): a book to read for every EPUB in it, opened by nobody here.
 * A folder at the top is its author, the way one is in Audiobooks, with
 * every EPUB in it and in the two levels of folders below it (a series, say);
 * an EPUB lying in Books itself is an author of its own until its own names
 * are read. */
static bool scan_books(ml_lib *out, caps_t *c, const char *root)
{
	names top = { 0 }, loose = { 0 };
	struct stat st;
	int i;

	if (stat(root, &st) != 0 || !S_ISDIR(st.st_mode)) return false;
	list_dir(root, &top, NULL, &loose);
	for (i = 0; i < top.n + loose.n; i++) {
		char dir[LIB_PATH * 2], rel[LIB_PATH];
		int before = out->nalbums;
		ml_artist *ar;

		if (i < top.n) {
			if (snprintf(dir, sizeof dir, "%s/%s", root, top.v[i]) >= (int)sizeof dir ||
			    snprintf(rel, sizeof rel, "Books/%s", top.v[i]) >= (int)sizeof rel)
				continue;
			add_text_books(out, c, dir, rel, 2);
		} else {
			add_text_book(out, &c->a, &c->t, "Books", loose.v[i - top.n]);
		}
		if (out->nalbums == before) continue;
		if (!grow((void **)&out->artists, out->nartists, &c->r, sizeof *out->artists)) {
			out->ntracks -= out->nalbums - before;
			out->nalbums = before;
			break;
		}
		ar = &out->artists[out->nartists++];
		if (i >= top.n) ml_clean_album(out->albums[before].name, NULL);
		snprintf(ar->name, sizeof ar->name, "%s",
		         i < top.n ? top.v[i] : out->albums[before].name);
		ar->first = before;
		ar->n = out->nalbums - before;
		ar->book = true;
	}
	names_free(&top);
	names_free(&loose);
	return true;
}

bool ml_scan_card(const char *card, ml_lib *out)
{
	char dir[LIB_PATH * 2];
	caps_t c = { 0 };
	bool music, books;

	memset(out, 0, sizeof *out);
	snprintf(dir, sizeof dir, "%s/Music", card);
	music = scan_into(out, &c, dir, "Music", false);
	snprintf(dir, sizeof dir, "%s/Audiobooks", card);
	books = scan_into(out, &c, dir, "Audiobooks", true);
	snprintf(dir, sizeof dir, "%s/Books", card);
	books = scan_books(out, &c, dir) || books;
	return music || books;
}

int ml_count(const ml_lib *l, bool books)
{
	int i, n = 0;

	for (i = 0; i < l->nalbums; i++)
		if (l->albums[i].book == books) n++;
	return n;
}

bool ml_folder_image(const char *root, const ml_lib *l, int al, char *out, size_t n)
{
	static const char *const NAMED[] = { "cover", "folder", NULL };
	char dir[LIB_PATH * 2], only[256] = "";
	const char *p;
	DIR *d;
	struct dirent *e;

	/* ChaOS: a tagged album's folder is Singles': no picture there is its */
	if (al >= 0 && al < l->nalbums && l->albums[al].tagged) return false;
	int pictures = 0, k;
	bool found = false;

	if (al < 0 || al >= l->nalbums || l->albums[al].n <= 0) return false;
	p = l->tracks[l->albums[al].first].path;
	snprintf(dir, sizeof dir, "%s/%.*s", root, (int)l->albums[al].folder, p);
	if (!(d = opendir(dir))) return false;
	while ((e = readdir(d)) && !found) {
		const char *dot = strrchr(e->d_name, '.');

		if (e->d_name[0] == '.' || !dot) continue;
		if (strcasecmp(dot, ".jpg") && strcasecmp(dot, ".jpeg") &&
		    strcasecmp(dot, ".png"))
			continue;
		for (k = 0; NAMED[k]; k++)
			if ((size_t)(dot - e->d_name) == strlen(NAMED[k]) &&
			    !strncasecmp(e->d_name, NAMED[k], strlen(NAMED[k])))
				found = true;
		if (found || pictures++ == 0)
			snprintf(only, sizeof only, "%s", e->d_name);
	}
	closedir(d);
	if (!found && pictures != 1) return false;
	return snprintf(out, n, "%s/%s", dir, only) < (int)n;
}

/* ---- ChaOS: Singles' songs as albums, by their tags ---------------------- */

typedef struct { int track; ml_song_tags t; int group; } sg_song;
typedef struct { char artist[128], album[128]; int *songs, n, cap; } sg_album;

static const sg_song *g_sort_songs;   /* qsort has no context */
/* by artist and album, letter case aside, then the folder's order: the
 * first song's spelling names the album */
static int sg_key_cmp(const void *a, const void *b)
{
	const sg_song *x = &g_sort_songs[*(const int *)a], *y = &g_sort_songs[*(const int *)b];
	int c;

	if ((c = strcasecmp(x->t.artist, y->t.artist))) return c;
	if ((c = strcasecmp(x->t.album, y->t.album))) return c;
	return *(const int *)a - *(const int *)b;
}

static int sg_song_cmp(const void *a, const void *b)
{
	const sg_song *x = &g_sort_songs[*(const int *)a], *y = &g_sort_songs[*(const int *)b];
	/* disc 0 is no number: disc 1, as the tracks' order has it (ti_track_cmp) */
	int dx = x->t.disc ? x->t.disc : 1, dy = y->t.disc ? y->t.disc : 1;

	if (dx != dy) return dx - dy;
	if (x->t.track != y->t.track) return x->t.track - y->t.track;
	return *(const int *)a - *(const int *)b;        /* the folder's order */
}

/* the albums' new places: an artist's albums together, folders' first */
typedef struct { const char *artist; bool book, tagged; const char *album; int old, order; } sg_place;
static int sg_place_cmp(const void *a, const void *b)
{
	const sg_place *x = a, *y = b;
	int c;

	if (x->book != y->book) return x->book - y->book;           /* music first */
	if (x->book) return x->order - y->order;                    /* books as scanned */
	if ((c = strcasecmp(x->artist, y->artist))) return c;
	if (x->tagged != y->tagged) return x->tagged - y->tagged;   /* folders' first */
	if (!x->tagged) return x->order - y->order;
	if ((c = strcasecmp(x->album, y->album))) return c;
	return x->order - y->order;
}

bool ml_split_singles(ml_lib *l, ml_tags_fn tags, void *ctx)
{
	int s, i, k, nsg = 0, left = 0, nplace = 0, na, nr = 0, nt = 0, cur = -1;
	sg_song *songs = NULL;
	sg_album *sg = NULL;
	sg_place *pl = NULL;
	ml_album *albums = NULL, *src;
	ml_artist *artists = NULL;
	ml_track *tracks = NULL;
	int *lefts = NULL;
	bool ok = false;

	for (s = 0; s < l->nalbums; s++) if (l->albums[s].singles && !l->albums[s].book) break;
	if (s == l->nalbums || !tags) return true;
	src = &l->albums[s];
	if (!(songs = calloc((size_t)src->n + 1, sizeof *songs)) || !(lefts = calloc((size_t)src->n + 1, sizeof *lefts)))
		goto out;
	/* the tagged songs sorted by artist and album, letter case aside, then
	 * by where they are in the folder, and each run of one album an album:
	 * n log n, where looking each song's album up was songs times albums
	 * (the review: 46 ms on a PC for 5000 one-song albums) */
	{
		int *ord = calloc((size_t)src->n + 1, sizeof *ord), no = 0;

		if (!ord) goto out;
		for (i = 0; i < src->n; i++) {
			sg_song *g = &songs[i];

			g->track = src->first + i;
			g->group = -1;
			if (!tags(ctx, l->tracks[g->track].path, &g->t) || !g->t.album[0] || !g->t.artist[0])
				lefts[left++] = i;
			else
				ord[no++] = i;
		}
		g_sort_songs = songs;
		qsort(ord, (size_t)no, sizeof *ord, sg_key_cmp);
		for (i = 0; i < no; i++) {
			sg_song *g = &songs[ord[i]];

			if (!nsg || strcasecmp(sg[nsg - 1].artist, g->t.artist) || strcasecmp(sg[nsg - 1].album, g->t.album)) {
				sg_album *more = realloc(sg, (size_t)(nsg + 1) * sizeof *sg);

				if (!more) { free(ord); g_sort_songs = NULL; goto out; }
				sg = more;
				memset(&sg[nsg], 0, sizeof sg[nsg]);
				snprintf(sg[nsg].artist, sizeof sg[nsg].artist, "%s", g->t.artist);
				snprintf(sg[nsg].album, sizeof sg[nsg].album, "%s", g->t.album);
				nsg++;
			}
			k = nsg - 1;
			if (sg[k].n == sg[k].cap) {
				int cap = sg[k].cap ? sg[k].cap * 2 : 8, *more = realloc(sg[k].songs, (size_t)cap * sizeof *more);

				if (!more) { free(ord); g_sort_songs = NULL; goto out; }
				sg[k].songs = more;
				sg[k].cap = cap;
			}
			sg[k].songs[sg[k].n++] = ord[i];
			g->group = k;
		}
		g_sort_songs = NULL;
		free(ord);
	}
	if (!nsg) { ok = true; goto out; }
	g_sort_songs = songs;
	for (k = 0; k < nsg; k++) qsort(sg[k].songs, (size_t)sg[k].n, sizeof *sg[k].songs, sg_song_cmp);
	g_sort_songs = NULL;

	/* every album's place: the folders' (Singles itself only if songs are
	 * left in it), then the tagged ones */
	na = l->nalbums - 1 + nsg + (left ? 1 : 0);
	if (!(pl = calloc((size_t)na, sizeof *pl))) goto out;
	for (i = 0; i < l->nartists; i++)
		for (k = l->artists[i].first; k < l->artists[i].first + l->artists[i].n; k++) {
			if (k == s && !left) continue;
			pl[nplace++] = (sg_place){ l->artists[i].name, l->artists[i].book, false,
			                           l->albums[k].name, k, k };
		}
	for (k = 0; k < nsg; k++) pl[nplace++] = (sg_place){ sg[k].artist, false, true, sg[k].album, -1 - k, k };
	qsort(pl, (size_t)nplace, sizeof *pl, sg_place_cmp);

	if (!(albums = calloc((size_t)nplace + 1, sizeof *albums)) ||
	    !(artists = calloc((size_t)nplace + 1, sizeof *artists)) ||
	    !(tracks = calloc((size_t)l->ntracks + 1, sizeof *tracks)))
		goto out;
	for (i = 0; i < nplace; i++) {
		ml_album *b = &albums[i];

		if (cur < 0 || pl[i].book != artists[cur].book || strcasecmp(pl[i].artist, artists[cur].name)) {
			cur = nr++;
			snprintf(artists[cur].name, sizeof artists[cur].name, "%s", pl[i].artist);
			artists[cur].first = i;
			artists[cur].book = pl[i].book;
		}
		artists[cur].n++;
		if (pl[i].old >= 0) {
			const ml_album *o = &l->albums[pl[i].old];

			*b = *o;
			b->first = nt;
			if (pl[i].old == s) {
				b->n = left;
				for (k = 0; k < left; k++) tracks[nt++] = l->tracks[songs[lefts[k]].track];
			} else {
				memcpy(&tracks[nt], &l->tracks[o->first], (size_t)o->n * sizeof *tracks);
				nt += o->n;
			}
		} else {
			const sg_album *g = &sg[-1 - pl[i].old];

			*b = *src;
			snprintf(b->name, sizeof b->name, "%s", g->album);
			b->tagged = true;
			b->first = nt;
			b->n = g->n;
			b->cover = 0;
			for (k = 0; k < g->n; k++)
				if (songs[g->songs[k]].t.picture) { b->cover = k; break; }
			for (k = 0; k < g->n; k++) tracks[nt++] = l->tracks[songs[g->songs[k]].track];
		}
	}
	if (nt != l->ntracks) goto out;      /* every song once: else left as it was */
	free(l->albums); free(l->artists); free(l->tracks);
	l->albums = albums; l->nalbums = nplace;
	l->artists = artists; l->nartists = nr;
	l->tracks = tracks;
	albums = NULL; artists = NULL; tracks = NULL;
	ok = true;
out:
	for (k = 0; k < nsg; k++) free(sg[k].songs);
	free(sg); free(songs); free(lefts); free(pl);
	free(albums); free(artists); free(tracks);
	return ok;
}

void ml_free(ml_lib *lib)
{
	free(lib->artists);
	free(lib->albums);
	free(lib->tracks);
	memset(lib, 0, sizeof *lib);
}

/* ---- the shelf's orders ----------------------------------------------------- */

static const struct { const char *name, *label, *book; } ORDERS[ML_ORDERS] = {
	[ML_BY_ARTIST] = { "artist", "Artist", "Author" },
	[ML_BY_ALBUM]  = { "album",  "Album",  "Title"  },
};

const char *ml_order_name(ml_order o)
{
	return ORDERS[(unsigned)o < ML_ORDERS ? o : ML_BY_ARTIST].name;
}

const char *ml_order_label(ml_order o, bool books)
{
	o = (unsigned)o < ML_ORDERS ? o : ML_BY_ARTIST;
	return books ? ORDERS[o].book : ORDERS[o].label;
}

ml_order ml_order_index(const char *name)
{
	int i;

	for (i = 0; name && i < ML_ORDERS; i++)
		if (!strcmp(ORDERS[i].name, name)) return (ml_order)i;
	return ML_BY_ARTIST;
}

/* An album as the album order compares it: its title, pointed at rather than
 * copied, and its number in the scan. The number is the tie-break, and it is
 * the artist one - the scan reads artists in order, so of two albums with the
 * same title the one whose artist comes first has the lower number. It is also
 * what keeps the order a function of the folder rather than of qsort. */
typedef struct { const char *key, *then; int al; } shelf_key;

/* By key, an empty one last, then by `then`, then in the scan's order */
static int by_key(const void *a, const void *b)
{
	const shelf_key *x = a, *y = b;
	int c;

	if (!x->key[0] != !y->key[0]) return !x->key[0] ? 1 : -1;
	if ((c = strcasecmp(x->key, y->key))) return c;
	if (x->then && y->then && (c = strcasecmp(x->then, y->then))) return c;
	return x->al - y->al;
}

int ml_shelf_order(const ml_lib *l, ml_order by, bool books, const ml_book_names *names,
                   int *out)
{
	shelf_key *k;
	int i, n = 0;
	bool named = books && names;

	for (i = 0; i < l->nalbums; i++)                  /* the scan's, by artist */
		if (l->albums[i].book == books) out[n++] = i;
	if ((by != ML_BY_ALBUM && !named) || n < 2) return n;
	k = malloc(sizeof *k * (size_t)n);
	if (!k) return n;
	for (i = 0; i < n; i++) {
		const ml_book_names *b = named ? &names[out[i]] : NULL;

		k[i].key  = !b ? l->albums[out[i]].name : by == ML_BY_ALBUM ? b->title : b->sort;
		k[i].then = b ? b->title : NULL;
		k[i].al   = out[i];
	}
	qsort(k, (size_t)n, sizeof *k, by_key);
	for (i = 0; i < n; i++) out[i] = k[i].al;
	free(k);
	return n;
}

size_t ml_shared_of(const ml_lib *l, const char *rel)
{
	size_t rl, shared = 0;
	const char **names;
	int k, n = 0;

	if (!l || !rel || l->ntracks <= 0) return 0;
	if (!(names = malloc((size_t)l->ntracks * sizeof *names))) return 0;
	rl = strlen(rel);
	for (k = 0; k < l->ntracks; k++) {
		const char *p = l->tracks[k].path;

		if (!strncmp(p, rel, rl) && p[rl] == '/' && !strchr(p + rl + 1, '/'))
			names[n++] = p + rl + 1;
	}
	if (n) shared = ml_shared_prefix(names, n);
	free(names);
	return shared;
}
