/* ChaOS: the screenshots' paths, list, names and deleting (src/shots.c). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "../src/shots.h"

static int fails;
static void ck(int c, const char *what) { if (!c) { printf("  FAIL %s\n", what); fails++; } }

static void touch(const char *p) { FILE *f = fopen(p, "w"); if (f) fclose(f); }

int main(void)
{
	char dir[512], p[600], l[64], names[8][SHOTS_NAME];
	const char *card = "/tmp/chaos-shots-check";
	struct stat st;
	struct tm tm = { .tm_year = 126, .tm_mon = 10, .tm_mday = 8, .tm_hour = 18,
	                 .tm_min = 5, .tm_sec = 9, .tm_isdst = -1 };
	time_t t = mktime(&tm);
	int n;

	if (system("rm -rf /tmp/chaos-shots-check")) { }
	printf("screenshots:\n");
	ck(shots_dir(card, "GB", "/mnt/SDCARD/Roms/GB/Zelda (USA).gb", dir, sizeof dir) &&
	   !strcmp(dir, "/tmp/chaos-shots-check/Screenshots/GB/Zelda (USA)"),
	   "a game's folder: its console's folder, its name less the extension");
	ck(shots_list(dir, names, 8) == 0, "none before the first");
	ck(shots_new_path(dir, t, p, sizeof p) &&
	   !strcmp(p, "/tmp/chaos-shots-check/Screenshots/GB/Zelda (USA)/2026-11-08 18.05.09.png"),
	   "named by when, with no colons, the folders made");
	ck(stat(dir, &st) == 0, "the folder is there");
	touch(p);
	/* MENU + X outside a game: five places, each its own folder, and none a
	 * console's (they are under ChaOS) */
	{
		char a[512], b[600];
		int i, k;

		for (i = 0; i < SHOTS_PLACES; i++) {
			ck(shots_place_dir(card, (shots_place)i, a, sizeof a) &&
			   !strncmp(a, "/tmp/chaos-shots-check/Screenshots/ChaOS/", 41) && a[41], "a place's folder");
			for (k = 0; k < i; k++)
				ck(shots_place_dir(card, (shots_place)k, b, sizeof b) && strcmp(a, b), "no two places share one");
		}
		ck(!shots_place_dir(card, SHOTS_MUSE, a, 12), "one that doesn't fit is refused");
		ck(shots_place_dir(card, SHOTS_LORE, a, sizeof a) && shots_new_path(a, t, b, sizeof b) &&
		   !strcmp(b, "/tmp/chaos-shots-check/Screenshots/ChaOS/Lore/2026-11-08 18.05.09.png"),
		   "one of Lore's");
		/* half written, under its hidden name, it is not listed */
		snprintf(b, sizeof b, "%s/.2026-11-08 18.05.09.png.new", a);
		touch(b);
		ck(shots_list(a, names, 8) == 0, "one being written isn't listed");
	}
	ck(shots_new_path(dir, t, p, sizeof p) && strstr(p, "18.05.09-2.png"),
	   "two in the same second do not collide");
	touch(p);
	t += 60;
	shots_new_path(dir, t, p, sizeof p);
	touch(p);
	snprintf(p, sizeof p, "%s/notes.txt", dir); touch(p);
	n = shots_list(dir, names, 8);
	ck(n == 3, "three listed, and not the text file");
	ck(n == 3 && !strcmp(names[0], "2026-11-08 18.06.09.png"), "newest first");
	shots_label(names[0], l, sizeof l);
	ck(!strcmp(l, "Nov 8, 6:06 PM"), "labelled by when");
	{
		/* as the launcher marks one it took with UI CRT Filter: once, a PNG alone */
		static const unsigned char end[] = { 0, 0, 0, 0, 'I', 'E', 'N', 'D', 0xae, 0x42, 0x60, 0x82 };
		char q[600];
		FILE *f;

		snprintf(q, sizeof q, "%s/%s", dir, names[1]);
		ck(!shots_mark_filtered(q) && !shots_filtered(q), "what is no PNG isn't marked");
		f = fopen(q, "wb");
		for (int k = 0; f && k < 40; k++) fputc(k, f);
		if (f) { fwrite(end, 1, sizeof end, f); fclose(f); }
		ck(!shots_filtered(q), "a screenshot without the filter doesn't say it has one");
		ck(shots_mark_filtered(q) && shots_filtered(q) && stat(q, &st) == 0 && st.st_size == 40 + 31 + 12, "one with it does");
	}
	ck(!shots_delete(dir, "../x.png"), "a name with a slash is refused");
	ck(shots_delete(dir, names[0]) && shots_list(dir, names, 8) == 2, "deleting one");
	unlink(p);
	n = shots_list(dir, names, 8);
	shots_delete(dir, names[0]);
	shots_delete(dir, names[1]);
	ck(stat(dir, &st) != 0, "the last one takes the game's folder with it");
	snprintf(p, sizeof p, "%s/Screenshots/GB", card);
	ck(stat(p, &st) != 0, "and the console's");
	if (system("rm -rf /tmp/chaos-shots-check")) { }
	printf(fails ? "FAIL\n" : "\nok: screenshots are kept per game\n");
	return fails != 0;
}
