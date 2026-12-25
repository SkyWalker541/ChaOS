/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: Change Artwork's searches and files (src/artfind.c).
 *
 *     make check-artfind
 *
 * The music reply is one MusicBrainz gave (tools/fixtures/musicbrainz), the
 * books' laid out as Open Library documents its own. No network, no device. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "../src/artfind.h"

static int fails;
static void ck(int c, const char *what) { if (!c) { printf("  FAIL %s\n", what); fails++; } }

#define DIR_ "/tmp/chaos-artfind-check"

static void put(const char *p, const char *b, size_t n) { FILE *f = fopen(p, "wb"); if (f) { fwrite(b, 1, n, f); fclose(f); } }
static int there(const char *p) { struct stat st; return stat(p, &st) == 0; }
static int same(const char *p, const char *b, size_t n)
{
	char got[256];
	FILE *f = fopen(p, "rb");
	size_t k = f ? fread(got, 1, sizeof got, f) : 0;

	if (f) fclose(f);
	return k == n && !memcmp(got, b, n);
}

int main(void)
{
	static const char JPG[] = "\xFF\xD8\xFF\xE0jpeg", PNG[] = "\x89PNG\r\n\x1a\npng", JPG2[] = "\xFF\xD8\xFF\xE1two";
	static artfind_item it[ARTFIND_MAX];
	char url[6144], s[64], *body;
	long len;
	FILE *f;
	int n, i, k;

	printf("artwork:\n");
	/* the words */
	ck(artfind_url(false, "The Bends & Radiohead", url, sizeof url) && strstr(url, "musicbrainz.org/ws/2/release/?query=") &&
	   strstr(url, "%28release%3A%22Bends%22%20OR%20artist%3A%22Bends%22%29%20AND%20") && !strstr(url, "%26"),
	   "every word in the title or the artist, and no lone &");
	ck(artfind_url(false, "a\"b\\", url, sizeof url) && strstr(url, "a%5C%22b%5C%5C"), "a quote and a backslash are only themselves");
	ck(!artfind_url(false, " - & ", url, sizeof url) && !artfind_url(true, "", url, sizeof url), "nothing to look for isn't looked for");
	ck(artfind_url(true, "Tidewater Ada", url, sizeof url) && strstr(url, "openlibrary.org/search.json?q=Tidewater%20Ada&"), "a book's");
	ck(!artfind_url(false, "long enough", url, 40), "an address that doesn't fit is refused, not cut");
	{
		char many[2000] = "";

		for (i = 0; i < 60; i++) strcat(many, "\xE3\x83\x8A\xE3\x83\x8A\xE3\x83\x8A ");
		ck(artfind_url(false, many, url, sizeof url), "sixty words of Japanese: the first ten");
	}
	/* cut in the middle of a character */
	snprintf(s, sizeof s, "ab\xE3\x83"); artfind_whole(s); ck(!strcmp(s, "ab"), "a piece of a character goes");
	snprintf(s, sizeof s, "ab\xC3\xA9"); artfind_whole(s); ck(!strcmp(s, "ab\xC3\xA9"), "a whole one stays");
	ck(artfind_plain("Son Little (Deluxe Edition) ", s, sizeof s) && !strcmp(s, "Son Little"), "an edition's name without it");
	ck(!artfind_plain("(What's the Story)", s, sizeof s) && !artfind_plain("Plain", s, sizeof s), "a name that is all brackets, or has none");

	/* a real reply: each record once, and the cover of its release group */
	f = fopen("tools/fixtures/musicbrainz/passion-pit.json", "rb");
	ck(f != NULL, "the fixture");
	if (f) {
		fseek(f, 0, SEEK_END); len = ftell(f); rewind(f);
		body = malloc((size_t)len);
		len = (long)fread(body, 1, (size_t)len, f);
		fclose(f);
		n = artfind_parse(false, body, (size_t)len, it, ARTFIND_MAX);
		ck(n >= 1 && !strcmp(it[0].title, "Chunk of Change") &&
		   !strcmp(it[0].url, "https://coverartarchive.org/release-group/038e07e0-18a6-42fe-937c-45d729b605e5/front-500"), "the record's cover");
		for (i = 0; i < n; i++) for (k = 0; k < i; k++) ck(strcmp(it[i].url, it[k].url), "a record offered twice");
		ck(artfind_parse(false, body, (size_t)len, it, 1) == 1, "no more than asked for");
		for (i = 0; i < len; i += 7) (void)artfind_parse(false, body, (size_t)i, it, ARTFIND_MAX);   /* cut anywhere */
		free(body);
	}
	{
		static const char R[] = "{\"releases\":[{\"title\":\"X\",\"date\":\"1995-03-13\",\"artist-credit\":[{\"name\":\"Radiohead\"}],"
			"\"release-group\":{\"id\":\"0a-1b\"}},{\"title\":\"Bad\",\"release-group\":{\"id\":\"../../x\"}},{\"title\":\"None\"}]}";
		static const char B[] = "{\"docs\":[{\"title\":\"A\"},{\"title\":\"Tidewater\",\"author_name\":[\"Ada Whitlock\",\"B\"],\"cover_i\":42,"
			"\"first_publish_year\":1970},{\"title\":\"No one\",\"cover_i\":43},{\"title\":\"Z\",\"cover_i\":-1}]}";

		n = artfind_parse(false, R, sizeof R - 1, it, ARTFIND_MAX);
		ck(n == 1 && !strcmp(it[0].by, "Radiohead, 1995"), "who and when; an id that is no id, and none, left out");
		n = artfind_parse(true, B, sizeof B - 1, it, ARTFIND_MAX);
		ck(n == 2 && !strcmp(it[0].url, "https://covers.openlibrary.org/b/id/42-L.jpg?default=false") &&
		   !strcmp(it[0].by, "Ada Whitlock, 1970") && !it[1].by[0], "books with a cover, and only those");
		ck(!artfind_parse(true, "<html>", 6, it, ARTFIND_MAX) && !artfind_parse(false, "", 0, it, ARTFIND_MAX), "an answer that is no answer");
	}

	/* the files */
	if (system("rm -rf " DIR_ " && mkdir -p " DIR_ "/Artist")) { }
	put(DIR_ "/a.jpg", JPG, sizeof JPG); put(DIR_ "/b.png", PNG, sizeof PNG); put(DIR_ "/c.jpg", JPG2, sizeof JPG2);
	put(DIR_ "/d.jpg", "not one", 7);
#define BASE DIR_ "/Artist/.media/An Album. Vol. 1"
	ck(artfind_put(BASE, DIR_ "/a.jpg") == 'j' && same(BASE ".jpg", JPG, sizeof JPG), "a first cover, its folder made");
	ck(artfind_put(BASE, DIR_ "/b.png") == 'p' && same(BASE ".png", PNG, sizeof PNG) && !there(BASE ".jpg"),
	   "a PNG over a JPEG: the JPEG, looked for first, doesn't hide it");
	ck(artfind_put(BASE, DIR_ "/c.jpg") == 'j' && same(BASE ".jpg", JPG2, sizeof JPG2) && !there(BASE ".png"), "and a JPEG over a PNG");
	ck(!artfind_put(BASE, DIR_ "/d.jpg") && !artfind_put(BASE, DIR_ "/none.jpg") && same(BASE ".jpg", JPG2, sizeof JPG2),
	   "what isn't a picture leaves the cover it had");
	ck(!there(BASE ".new"), "nothing half done left");
	ck(artfind_clear(BASE) && !there(BASE ".jpg") && artfind_clear(BASE), "back to the files' own, and again");
	if (system("rm -rf " DIR_)) { }
	if (fails) { printf("artwork: %d FAILED\n", fails); return 1; }
	printf("ok: artwork is looked for by name and kept whole\n");
	return 0;
}
