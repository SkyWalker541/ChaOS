/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: check-playlist. Muse's playlists as M3U files (src/playlist.h):
 * written so other players read them, read back as other players write
 * them, added to without a song twice, a song taken out, renamed, deleted,
 * and names a FAT card can hold. New for 2.9.2-test (playlists with X). */
#include "../src/playlist.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int fails;
#define ck(c, what) do { if (c) printf("  ok  %s\n", what); \
                         else { printf("  FAIL %s\n", what); fails++; } } while (0)

static void put(const char *file, const char *text)
{
	FILE *f = fopen(file, "w");

	fputs(text, f);
	fclose(f);
}

static char *slurp(const char *file)
{
	static char buf[4096];
	FILE *f = fopen(file, "r");
	size_t n;

	if (!f) return NULL;
	n = fread(buf, 1, sizeof buf - 1, f);
	buf[n] = '\0';
	fclose(f);
	return buf;
}

int main(void)
{
	char card[] = "/tmp/plcheckXXXXXX", file[1200], out[1024];
	char names[8][PL_NAME];
	char **got;
	char *songs[] = { "Music/Alpha/One/01 First.mp3", "Music/Beta/Two/02 Second.flac",
	                  "Music/Singles/Red.mp3" };
	int n;

	if (!mkdtemp(card)) return 1;
	printf("check-playlist\n");

	/* nothing yet: no list, and a read says so */
	ck(pl_list(card, names, 8) == 0, "no folder: no playlists");
	ck(pl_read(card, "None", &got) == -1, "a missing one can't be read");

	/* written: the folder made, #EXTM3U, lines relative to the folder */
	ck(pl_write(card, "Road Trip", songs, 3), "written");
	snprintf(file, sizeof file, "%s/Music/Playlists/Road Trip.m3u", card);
	ck(slurp(file) && !strcmp(slurp(file), "#EXTM3U\n../Alpha/One/01 First.mp3\n"
	                                         "../Beta/Two/02 Second.flac\n../Singles/Red.mp3\n"),
	   "as other players write it: ../Artist/Album/file");
	snprintf(file, sizeof file, "%s/Music/Playlists/Road Trip.m3u.new", card);
	ck(access(file, F_OK) != 0, "no .new left behind");
	n = pl_read(card, "Road Trip", &got);
	ck(n == 3 && !strcmp(got[0], songs[0]) && !strcmp(got[2], songs[2]), "read back as written");
	pl_free(got, n);

	/* added to: once each, at the end */
	{
		char *more[] = { "Music/Singles/Red.mp3", "Music/Gamma/Three/03 Third.mp3",
		                 "Music/Gamma/Three/03 Third.mp3" };

		ck(pl_add(card, "Road Trip", more, 3) == 1, "a song already in it, and one twice: one added");
		n = pl_read(card, "Road Trip", &got);
		ck(n == 4 && !strcmp(got[3], "Music/Gamma/Three/03 Third.mp3"), "at the end");
		pl_free(got, n);
		ck(pl_add(card, "Fresh", more, 2) == 2 && pl_exists(card, "Fresh"), "added to a new one: made");
	}

	/* taken out */
	ck(pl_remove(card, "Road Trip", 1), "the second taken out");
	n = pl_read(card, "Road Trip", &got);
	ck(n == 3 && !strcmp(got[1], "Music/Singles/Red.mp3"), "and the rest closed up");
	pl_free(got, n);
	ck(!pl_remove(card, "Road Trip", 3) && !pl_remove(card, "Road Trip", -1), "no such song: refused");

	/* as other players and computers write them */
	snprintf(file, sizeof file, "%s/Music/Playlists/From PC.m3u8", card);
	{
		char text[2048];

		snprintf(text, sizeof text,
		         "\xEF\xBB\xBF#EXTM3U\r\n#EXTINF:123,Alpha - First\r\n..\\Alpha\\One\\01 First.mp3\r\n"
		         "\r\n# a comment\r\nMusic/Beta/Two/02 Second.flac\r\n%s/Music/Singles/Red.mp3\r\n"
		         "/elsewhere/Music/x.mp3\r\n../../../outside.mp3\r\n./../Gamma/./Three/03 Third.mp3\n"
		         "file://%s/Music/Delta/d.mp3", card, card);
		put(file, text);
	}
	n = pl_read(card, "From PC", &got);
	ck(n == 5, "a BOM, CRLF, #EXTINF, comments and blanks passed over; off-card paths refused");
	if (n == 5) {
		ck(!strcmp(got[0], "Music/Alpha/One/01 First.mp3"), "backslashes, relative");
		ck(!strcmp(got[1], "Music/Beta/Two/02 Second.flac"), "from the card's root");
		ck(!strcmp(got[2], "Music/Singles/Red.mp3"), "a full path on this card");
		ck(!strcmp(got[3], "Music/Gamma/Three/03 Third.mp3"), "./ and ../ worked out");
		ck(!strcmp(got[4], "Music/Delta/d.mp3"), "file:// and no newline at the end");
	}
	pl_free(got, n);
	ck(!pl_resolve(card, "../../../etc/passwd", out, sizeof out), "can't leave the card");

	/* the list: both extensions, sorted, ._ files passed over */
	snprintf(file, sizeof file, "%s/Music/Playlists/._Road Trip.m3u", card);
	put(file, "junk");
	snprintf(file, sizeof file, "%s/Music/Playlists/notes.txt", card);
	put(file, "x");
	n = pl_list(card, names, 8);
	ck(n == 3 && !strcmp(names[0], "Fresh") && !strcmp(names[1], "From PC") &&
	   !strcmp(names[2], "Road Trip"), "listed: Fresh, From PC, Road Trip");

	/* an .m3u8 added to stays an .m3u8 */
	{
		char *one[] = { "Music/Epsilon/e.mp3" };

		ck(pl_add(card, "From PC", one, 1) == 1, "added to an .m3u8");
		snprintf(file, sizeof file, "%s/Music/Playlists/From PC.m3u", card);
		ck(access(file, F_OK) != 0, "kept as its .m3u8, not a second file");
	}

	/* an edit keeps what it doesn't change: #EXTINF, songs elsewhere, long
	 * lines (the separate review: a rewrite dropped them) */
	{
		char text[4096], longp[1400], *one[] = { "Music/Zeta/z.mp3" };
		int i;

		for (i = 0; i < (int)sizeof longp - 1; i++) longp[i] = 'a';
		longp[sizeof longp - 1] = '\0';
		snprintf(text, sizeof text, "#EXTM3U\n#EXTINF:10,Keep - Me\n../Alpha/One/01 First.mp3\n"
		         "/elsewhere/Music/x.mp3\n../%s.mp3\n#EXTINF:20,Drop - Me\n../Beta/b.mp3\n", longp);
		snprintf(file, sizeof file, "%s/Music/Playlists/Mixed.m3u", card);
		put(file, text);
		ck(pl_add(card, "Mixed", one, 1) == 1, "added to a computer's playlist");
		ck(strstr(slurp(file) ? slurp(file) : "", "#EXTINF:10,Keep - Me\n") &&
		   strstr(slurp(file), "/elsewhere/Music/x.mp3\n") && strstr(slurp(file), "../Zeta/z.mp3\n"),
		   "its #EXTINF and off-card lines kept, the song at the end");
		ck(pl_remove(card, "Mixed", 1), "the second song it reads taken out");
		ck(!strstr(slurp(file), "Drop - Me") && !strstr(slurp(file), "../Beta/b.mp3") &&
		   strstr(slurp(file), "Keep - Me") && strstr(slurp(file), "/elsewhere/Music/x.mp3"),
		   "with its own #EXTINF, and only it");
		{
			FILE *f = fopen(file, "r");
			char *l = NULL;
			size_t c = 0;
			bool longkept = false;

			while (f && getline(&l, &c, f) > 0) if (strlen(l) > 1300) longkept = true;
			free(l);
			if (f) fclose(f);
			ck(longkept, "a line too long to read kept whole");
		}
	}

	/* renamed, deleted */
	ck(!pl_rename(card, "Fresh", "Road Trip"), "renamed onto another: refused");
	ck(pl_rename(card, "Fresh", "Morning"), "renamed");
	ck(pl_exists(card, "Morning") && !pl_exists(card, "Fresh"), "under its new name only");
	ck(pl_rename(card, "Morning", "morning") && pl_exists(card, "morning"), "only the case changed");
	ck(pl_delete(card, "morning") && !pl_exists(card, "morning"), "deleted");
	ck(!pl_delete(card, "morning"), "deleted twice: refused");

	/* names */
	ck(pl_clean_name("  My/Mix: \"Best\"?*  ", out, sizeof out) && !strcmp(out, "MyMix Best"),
	   "what FAT refuses taken out, ends trimmed");
	ck(!pl_clean_name(" ..  ", out, sizeof out), "nothing left: no name");
	ck(pl_clean_name("Caf\xC3\xA9", out, 5) && !strcmp(out, "Caf"), "not cut mid-character");
	ck(pl_clean_name("Caf\xC3\xA9", out, 6) && !strcmp(out, "Caf\xC3\xA9"), "whole when it fits");

	{
		char cmd[1100];

		snprintf(cmd, sizeof cmd, "rm -rf '%s'", card);
		if (system(cmd)) { }
	}
	printf(fails ? "check-playlist: %d FAILED\n" : "check-playlist: all ok\n", fails);
	return fails != 0;
}
