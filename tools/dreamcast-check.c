/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: Dreamcast's request from one launcher to the next process, the BIOS,
 * and the disc files its shelf takes (src/dreamcast.h, src/library.c). */
#include "dreamcast.h"
#include "library.h"

#include <stdlib.h>
#include <sys/stat.h>

static int bad;
static void ck(bool ok, const char *what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); if (!ok) bad++; }
static void touch(const char *p) { FILE *f = fopen(p, "w"); if (f) { fputs("x", f); fclose(f); } }

int main(void)
{
	char dir[] = "/tmp/dccheckXXXXXX", p[300], file[256], title[256];
	game_list l;
	int i, n = 0;
	bool menu = true;

	if (!mkdtemp(dir)) return 1;
	snprintf(p, sizeof p, "%s/req", dir);
	ck(!dc_request_take(p, file, sizeof file, title, sizeof title, &menu), "no request, no game");
	ck(dc_request_write(p, "Crazy Taxi (USA)/Crazy Taxi (USA).gdi", "Crazy Taxi", false), "a request is left");
	ck(dc_request_take(p, file, sizeof file, title, sizeof title, &menu) &&
	   !strcmp(file, "Crazy Taxi (USA)/Crazy Taxi (USA).gdi") && !strcmp(title, "Crazy Taxi") && !menu, "and read back whole");
	ck(!dc_request_take(p, file, sizeof file, title, sizeof title, &menu), "once: the next launcher starts no game by itself");
	ck(dc_request_write(p, "Rez.chd", "Rez", true) && dc_request_take(p, file, sizeof file, title, sizeof title, &menu) && menu &&
	   !strcmp(title, "Rez"), "and one gone back into at start-up, with its menu");
	ck(!dc_request_write(p, "two\nlines.chd", "x", false), "a name that would read as two lines is refused");
	{ FILE *f = fopen(p, "w"); fputs("cut short", f); fclose(f); }
	ck(!dc_request_take(p, file, sizeof file, title, sizeof title, &menu), "one cut short is no game");

	ck(!dc_bios_there(dir), "no BIOS");
	snprintf(p, sizeof p, "%s/Bios", dir); mkdir(p, 0755);
	snprintf(p, sizeof p, "%s/Bios/DC", dir); mkdir(p, 0755);
	snprintf(p, sizeof p, "%s/Bios/DC/dc_boot.bin", dir); touch(p);
	ck(dc_bios_there(dir), "Bios/DC/dc_boot.bin is the BIOS");
	unlink(p);
	snprintf(p, sizeof p, "%s/Bios/dc_boot.bin", dir); touch(p);
	ck(dc_bios_there(dir), "and Bios/dc_boot.bin");

	/* the shelf: a .gdi's tracks are no games, in a folder or not */
	snprintf(p, sizeof p, "%s/Dreamcast", dir); mkdir(p, 0755);
	snprintf(p, sizeof p, "%s/Dreamcast/Rez.chd", dir); touch(p);
	snprintf(p, sizeof p, "%s/Dreamcast/Ikaruga.cdi", dir); touch(p);
	snprintf(p, sizeof p, "%s/Dreamcast/track03.bin", dir); touch(p);
	snprintf(p, sizeof p, "%s/Dreamcast/Soulcalibur", dir); mkdir(p, 0755);
	snprintf(p, sizeof p, "%s/Dreamcast/Soulcalibur/disc.gdi", dir); touch(p);
	snprintf(p, sizeof p, "%s/Dreamcast/Soulcalibur/track01.bin", dir); touch(p);
	snprintf(p, sizeof p, "%s/Dreamcast/Soulcalibur/track02.raw", dir); touch(p);
	memset(&l, 0, sizeof l);
	lib_scan(dir, "Dreamcast", "chd,gdi,cdi,m3u", &l);
	for (i = 0; i < l.count; i++) n += !strcmp(l.items[i].file, "Soulcalibur/disc.gdi");
	ck(l.count == 3 && n == 1, "three games: a .chd, a .cdi and a folder started by its .gdi");
	lib_free(&l);
	snprintf(p, sizeof p, "rm -rf %s", dir);
	if (system(p)) return 1;
	return bad ? 1 : 0;
}
