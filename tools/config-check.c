/* SPDX-License-Identifier: GPL-3.0-or-later */
/* make check-config: systems.cfg read into the shelf's table (src/config.c).
 *
 * What broke: the table held 20 for the systems the file names and the
 * shelves the launcher adds together, so a card with systems added lost
 * Muse, then Recently Played, then Favorites, one by one, with nothing said
 * (TortOS 2.3.0, db7390c). The file may name 30 now, each added shelf keeps
 * a slot whatever it holds, and a load fills each slot it uses whole. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/config.h"

static int fails;
#define ck(c, m) do { if (!(c)) { fails++; printf("  FAIL: %s\n", m); } else printf("  ok: %s\n", m); } while (0)

static void write_cfg(const char *path, int n, const char *prefix)
{
	FILE *f = fopen(path, "w");
	int i;

	if (!f) { perror(path); exit(1); }
	fprintf(f, "# a comment, and a line that isn't a system\nnot|a|system\n");
	for (i = 0; i < n; i++)
		fprintf(f, "sys|%s %d|Folder%d|core_libretro.so|T%d|C.png|FF0000|gb\n", prefix, i, i, i);
	fclose(f);
}

int main(void)
{
	static systems_cfg c;
	const char *p = "/tmp/chaos-config-check.cfg";

	printf("systems.cfg into the shelf's slots:\n");
	ck(CFG_MAX_SYSTEMS - CFG_MAX_LISTED >= 3,
	   "a slot each for Favorites, Recently Played and Muse beyond the listed");

	write_cfg(p, 40, "Sys");
	ck(cfg_load_systems(p, &c) && c.count == CFG_MAX_LISTED,
	   "a file naming 40 loads 30, the most it may name");
	ck(!strcmp(c.systems[29].name, "Sys 29") && !strcmp(c.systems[29].folder, "Folder29") &&
	   !strcmp(c.systems[29].exts, "gb") && c.systems[29].accent == 0xFF0000,
	   "the last one whole");

	/* again, shorter, over the same table: each slot it fills is whole, and
	 * nothing past the count is read */
	c.systems[0].disc_bios[0] = 'X';
	write_cfg(p, 14, "New");
	ck(cfg_load_systems(p, &c) && c.count == 14, "a shorter file after it loads its 14");
	ck(!strcmp(c.systems[0].name, "New 0") && c.systems[0].disc_bios[0] == '\0',
	   "a slot filled again keeps nothing of the one before");

	ck(!cfg_load_systems("/tmp/chaos-config-check-none.cfg", &c) && c.count == 0,
	   "no file: false, and nothing counted");
	remove(p);
	if (fails) { printf("\n%d FAILED\n", fails); return 1; }
	printf("\nok: systems.cfg fills the shelf's slots, with room for the added shelves\n");
	return 0;
}
