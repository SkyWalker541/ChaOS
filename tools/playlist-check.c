/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: check-playlist. Muse's playlists as M3U files (src/playlist.h):
 * written so other players read them, read back as other players write
 * them, added to without a song twice, a song taken out, renamed, deleted,
 * and names a FAT card can hold. New for 2.9.2-test (playlists with X). */
#include "../src/playlist.h"

#include <stdio.h>
#include <time.h>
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

	/* a big genre into a big playlist, in the order given, each once (the
	 * separate review: adding compared every pair, seconds on a Brick) */
	{
		enum { BIG = 4000 };
		char **big = calloc(BIG, sizeof *big);
		struct timespec t0, t1;
		int i, ok_order = 1;
		double ms;

		for (i = 0; i < BIG; i++) {
			big[i] = malloc(64);
			snprintf(big[i], 64, "Music/Big/Album %d/%02d Song %d.mp3", (i * 7919) % 97, i % 20, i);
		}
		ck(pl_add(card, "Big", big, BIG / 2) == BIG / 2, "half of them added");
		clock_gettime(CLOCK_MONOTONIC, &t0);
		/* the whole list again, the first half already there, and one given twice */
		big[BIG - 1] = strcpy(big[BIG - 1], big[BIG - 2]);
		ck(pl_add(card, "Big", big, BIG) == BIG / 2 - 1, "the rest added, once each");
		clock_gettime(CLOCK_MONOTONIC, &t1);
		ms = (t1.tv_sec - t0.tv_sec) * 1e3 + (t1.tv_nsec - t0.tv_nsec) / 1e6;
		printf("  (4000 against 2000: %.0f ms)\n", ms);
		ck(ms < 150, "4000 against 2000 in under 150 ms");
		n = pl_read(card, "Big", &got);
		for (i = 0; i < n && i < BIG - 1; i++) ok_order &= !strcmp(got[i], big[i]);
		ck(n == BIG - 1 && ok_order, "every song once, in the order given");
		pl_free(got, n);
		for (i = 0; i < BIG; i++) free(big[i]);
		free(big);
		ck(pl_delete(card, "Big"), "and deleted, for the checks after");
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

	/* songs renamed on the transfer page: the playlist follows, its other
	 * lines as they were (it lost each one renamed, until 2026-12-26) */
	{
		char f1[1100], got[2000] = "";
		pl_move mv[] = {
			{ "Music/Singles/x.mp3", "Music/Singles/Blur - Song 2.mp3" },
			{ "Music/old_album/03.used.mp3", "Music/old_album/03 - Used.mp3" },
			{ "Music/old_album", "Music/New Album" },
		};
		FILE *f;

		snprintf(f1, sizeof f1, "%s/Music/Playlists/Follow.m3u", card);
		put(f1, "#EXTM3U\n#EXTINF:12,Used\n..\\old_album\\03.used.mp3\nMusic/Singles/x.mp3\n"
		        "../old_album 2/03.used.mp3\n../old_album/04.mp3\n");
		ck(pl_follow(card, mv, 3) == 3, "three songs follow");
		if ((f = fopen(f1, "r"))) { got[fread(got, 1, sizeof got - 1, f)] = 0; fclose(f); }
		ck(!strcmp(got, "#EXTM3U\n#EXTINF:12,Used\n../New Album/03 - Used.mp3\n../Singles/Blur - Song 2.mp3\n"
		                "../old_album 2/03.used.mp3\n../New Album/04.mp3\n"), "and nothing else changed");
		ck(pl_follow(card, mv, 3) == 0, "once");
		pl_delete(card, "Follow");
	}

	/* an .m3u and an .m3u8 of one name: renamed and deleted together
	 * (the separate review: the other came back) */
	{
		char f1[1100], f2[1100];

		snprintf(f1, sizeof f1, "%s/Music/Playlists/Twin.m3u", card);
		snprintf(f2, sizeof f2, "%s/Music/Playlists/Twin.m3u8", card);
		put(f1, "#EXTM3U\n");
		put(f2, "#EXTM3U\n");
		ck(pl_rename(card, "Twin", "Pair"), "a doubled one renamed");
		ck(!pl_exists(card, "Twin"), "neither file left under the old name");
		ck(pl_delete(card, "Pair") && !pl_exists(card, "Pair"), "and deleted, both files");
	}

	{
		char cmd[1100];

		snprintf(cmd, sizeof cmd, "rm -rf '%s'", card);
		if (system(cmd)) { }
	}
	printf(fails ? "check-playlist: %d FAILED\n" : "check-playlist: all ok\n", fails);
	return fails != 0;
}
