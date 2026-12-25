/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: Muse Classic's tag index (src/tagindex.h): kept and read back as it
 * was, a changed song found stale, songs gone dropped, a line that doesn't
 * parse passed over, a tab in a tag not breaking the file, the order kept
 * however entries arrive, and a file that can't be written leaving the old
 * one. make check-tagindex. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "../src/tagindex.h"

static int bad;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); bad = 1; } } while (0)

int main(void)
{
	char dir[] = "/tmp/tagindex.XXXXXX", file[300], cmd[400];
	ti_index ix, back;
	file_tags t;
	ti_entry *e;
	FILE *f;
	int i;

	if (!mkdtemp(dir)) return 1;
	snprintf(file, sizeof file, "%s/muse-tags.tsv", dir);
	CHECK(ti_load(&ix, file) && ix.n == 0, "no file: an empty index");

	memset(&t, 0, sizeof t);
	t.track = 3; t.disc = 1;
	snprintf(t.genre, sizeof t.genre, "Jazz");
	snprintf(t.composer, sizeof t.composer, "Some\tOne");      /* a tab in a tag */
	snprintf(t.title, sizeof t.title, "A Song");
	snprintf(t.year, sizeof t.year, "1999");
	snprintf(t.artist, sizeof t.artist, "Westlife");
	snprintf(t.album, sizeof t.album, "Coast to Coast");
	/* out of order on purpose */
	ti_put(&ix, "Music/A/y/01.mp3", 200, 6, &t);
	t.picture = true;
	ti_put(&ix, "Music/B/x/02.mp3", 100, 5, &t);
	ti_put(&ix, "Music/C/z/03.mp3", 300, 7, NULL);
	for (i = 1; i < ix.n; i++)
		CHECK(strcmp(ix.e[i - 1].path, ix.e[i].path) < 0, "kept in order");
	CHECK(ti_save(&ix, file, false), "written");

	CHECK(ti_load(&back, file) && back.n == 3, "read back, three (%d)", back.n);
	e = ti_find(&back, "Music/B/x/02.mp3");
	CHECK(e && e->track == 3 && e->disc == 1 && !strcmp(e->genre, "Jazz") && !strcmp(e->title, "A Song") &&
	      !strcmp(e->year, "1999"), "the fields as they were");
	CHECK(e && !strcmp(e->composer, "Some One"), "a tab in a tag kept as a space");
	/* ChaOS: a Single's own artist and album, kept (2026-12-19: every
	 * Single read as artist and album "Singles") */
	CHECK(e && !strcmp(e->artist, "Westlife") && !strcmp(e->album, "Coast to Coast"),
	      "its artist and album kept");
	CHECK(e && e->picture, "that it carries a picture, kept");
	e = ti_find(&back, "Music/A/y/01.mp3");
	CHECK(e && !e->picture, "and that one doesn't");
	e = ti_find(&back, "Music/C/z/03.mp3");
	CHECK(e && e->track == 0 && !e->genre[0], "a song with no tags");
	CHECK(!ti_stale(&back, "Music/A/y/01.mp3", 200, 6), "the same size and time: not read again");
	CHECK(ti_stale(&back, "Music/A/y/01.mp3", 201, 6), "a new size: read again");
	CHECK(ti_stale(&back, "Music/A/y/01.mp3", 200, 9), "a new time: read again");
	CHECK(ti_stale(&back, "Music/D/new.mp3", 1, 1), "a new song: read");
	/* seen: A (asked above) and B; C not */
	(void)ti_stale(&back, "Music/B/x/02.mp3", 100, 5);
	CHECK(ti_save(&back, file, true), "written, the songs gone dropped");
	ti_free(&back);
	CHECK(ti_load(&back, file) && back.n == 2 && !ti_find(&back, "Music/C/z/03.mp3"),
	      "a song no longer on the card is gone (%d)", back.n);
	ti_free(&back);

	/* a damaged file: lines that don't parse, one far too long */
	f = fopen(file, "w");
	fprintf(f, "garbage\nMusic/ok.mp3\t1\t2\t4\t0\t\t\t\t\tTitle\t\t\t0\n\t\t\n");
	for (i = 0; i < 5000; i++) fputc('x', f);
	fprintf(f, "\nMusic/after.mp3\t1\t2\t5\t0\t\t\t\t\tAfter\tAn Artist\tAn Album\t1\n");
	/* a line as image 6 wrote it, without the picture: read again */
	fprintf(f, "Music/six.mp3\t1\t2\t5\t0\t\t\t\t\tSix\tAn Artist\tAn Album\n");
	/* a line as image 5 wrote it, without the artist and album: read again */
	fprintf(f, "Music/old.mp3\t1\t2\t5\t0\t\t\t\t\tOld\n");
	fclose(f);
	CHECK(ti_load(&back, file) && back.n == 2 && ti_find(&back, "Music/ok.mp3") &&
	      ti_find(&back, "Music/after.mp3"), "the lines that parse, and none of the rest (%d)", back.n);
	CHECK(!ti_find(&back, "Music/old.mp3"), "a line from before the artist was kept: read again");
	CHECK(!ti_find(&back, "Music/six.mp3"), "a line from before the picture was kept: read again");
	CHECK(ti_find(&back, "Music/after.mp3") && ti_find(&back, "Music/after.mp3")->picture,
	      "a picture read back from the file");
	ti_free(&back);

	/* a folder that can't take the new file: the old one left as it was */
	snprintf(cmd, sizeof cmd, "%s/nowhere/muse-tags.tsv", dir);
	CHECK(!ti_save(&ix, cmd, false), "not written where it can't be");
	ti_free(&ix);

	snprintf(cmd, sizeof cmd, "rm -rf '%s'", dir);
	if (system(cmd) != 0) { }
	if (bad) { printf("tagindex: FAILED\n"); return 1; }
	printf("ok: the tag index kept, read back, refreshed and mended\n");
	return 0;
}
