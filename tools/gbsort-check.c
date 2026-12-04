/* ChaOS: Game Boy and Neo Geo Pocket games into their folders (src/gbsort.h),
 * on a card made here */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "../src/gbsort.h"

static int fails;
#define CK(c, ...) do { if (!(c)) { printf("  FAIL "); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

static char base[64];

static void put(const char *rel, int flag)
{
	char p[600];
	FILE *f;
	unsigned char r[0x200] = { 0 };

	snprintf(p, sizeof p, "%s/%s", base, rel);
	{
		char d[600], *s;
		snprintf(d, sizeof d, "%s", p);
		for (s = d + 1; *s; s++) if (*s == '/') { *s = 0; mkdir(d, 0755); *s = '/'; }
	}
	f = fopen(p, "wb");
	r[0x143] = (unsigned char)(flag < 0 ? 0 : flag);
	fwrite(r, 1, flag < 0 ? 4 : sizeof r, f);
	fclose(f);
}

/* A Neo Geo Pocket cartridge's header: SNK's licence (or `lic`), its catalog
 * and sub-catalog, and its mode byte (0x00 mono, 0x10 color) */
static void put_ngp(const char *rel, const char *lic, unsigned catalog, unsigned sub, unsigned mode)
{
	char p[600];
	FILE *f;
	unsigned char r[0x200] = { 0 };

	snprintf(p, sizeof p, "%s/%s", base, rel);
	{
		char d[600], *s;
		snprintf(d, sizeof d, "%s", p);
		for (s = d + 1; *s; s++) if (*s == '/') { *s = 0; mkdir(d, 0755); *s = '/'; }
	}
	memcpy(r, lic ? lic : "COPYRIGHT BY SNK CORPORATION", 28);
	r[0x20] = catalog & 0xff;
	r[0x21] = catalog >> 8;
	r[0x22] = (unsigned char)sub;
	r[0x23] = (unsigned char)mode;
	f = fopen(p, "wb");
	fwrite(r, 1, sizeof r, f);
	fclose(f);
}

static int there(const char *rel)
{
	char p[600];
	snprintf(p, sizeof p, "%s/%s", base, rel);
	return access(p, F_OK) == 0;
}

static const gbs_move *find(const gbs_move *m, int n, const char *file)
{
	int i;
	for (i = 0; i < n; i++) if (!strcmp(m[i].file, file)) return &m[i];
	return NULL;
}

int main(void)
{
	static gbs_move m[64];
	char roms[128], shared[128], cache[160], cmd[1024];
	const gbs_move *x;
	int n, i;

	snprintf(base, sizeof base, "/tmp/gbsort-XXXXXX");
	if (!mkdtemp(base)) return 1;
	snprintf(roms, sizeof roms, "%s/Roms", base);
	snprintf(shared, sizeof shared, "%s/shared", base);
	snprintf(cache, sizeof cache, "%s/gbsort.cache", base);

	put("Roms/Game Boy/Tetris.gb", 0x00);                 /* right */
	put("Roms/Game Boy/Quest Color.gb", 0x80);            /* GB Studio color: to Color */
	put("Roms/Game Boy/Only.gbc", 0xC0);                  /* Color only: to Color */
	put("Roms/Game Boy Color/Mono.gbc", 0x00);            /* mono named .gbc: to Game Boy */
	put("Roms/Game Boy Color/Zelda DX.gbc", 0x80);        /* right */
	put("Roms/Game Boy Color/Twin.gb", 0x00);             /* to Game Boy, which has a Twin.gb */
	put("Roms/Game Boy/Twin.gb", 0x00);
	put("Roms/Game Boy/Broken.gb", -1);                   /* too short to read: left */
	put("Roms/Game Boy/notes.txt", 0x80);                 /* not a game file */
	/* its things */
	put("Roms/Game Boy/.media/Quest Color.png", 0);
	put("Roms/Game Boy/.media/Quest Color.Extra.png", 0); /* another name's: stays */
	put("Saves/States/Game Boy/Quest Color.gb.auto.state", 0);
	put("Saves/States/Game Boy/Quest Color.gb.auto.bmp", 0);
	put("Saves/States/Game Boy/Quest Color.gb.1.state", 0);
	put("Cheats/Game Boy/Quest Color.cht", 0);

	n = gbs_scan(roms, cache, m, 64);
	CK(n == 4, "four in the other folder, not %d", n);
	CK((x = find(m, n, "Quest Color.gb")) && !strcmp(x->to, GBS_GBC) && !x->clash && !strcmp(x->name, "Quest Color"),
	   "a color .gb goes to Game Boy Color");
	CK((x = find(m, n, "Only.gbc")) && !strcmp(x->to, GBS_GBC), "a Color-only cartridge too");
	CK((x = find(m, n, "Mono.gbc")) && !strcmp(x->to, GBS_GB), "a mono .gbc goes to Game Boy");
	CK((x = find(m, n, "Twin.gb")) && x->clash, "a name the other folder has is a clash");
	CK(!find(m, n, "Tetris.gb") && !find(m, n, "Broken.gb") && !find(m, n, "notes.txt"),
	   "the right ones, the unreadable and the non-games are left");

	x = find(m, n, "Quest Color.gb");
	CK(x && gbs_move_files(roms, shared, base, x), "moved");
	CK(there("Roms/Game Boy Color/Quest Color.gb") && !there("Roms/Game Boy/Quest Color.gb"), "the game");
	CK(there("Roms/Game Boy Color/.media/Quest Color.png") && there("Roms/Game Boy/.media/Quest Color.Extra.png"),
	   "its box art, and not another name's");
	CK(there("Saves/States/Game Boy Color/Quest Color.gb.auto.state") &&
	   there("Saves/States/Game Boy Color/Quest Color.gb.auto.bmp") &&
	   there("Saves/States/Game Boy Color/Quest Color.gb.1.state") &&
	   !there("Saves/States/Game Boy/Quest Color.gb.auto.state"), "its states and their pictures");
	CK(there("Cheats/Game Boy Color/Quest Color.cht") && !there("Cheats/Game Boy/Quest Color.cht"), "its cheats");
	x = find(m, n, "Twin.gb");
	CK(x && !gbs_move_files(roms, shared, base, x) && there("Roms/Game Boy Color/Twin.gb"), "a clash isn't moved");

	/* again: the cache is used, and what moved is no longer listed */
	n = gbs_scan(roms, cache, m, 64);
	CK(n == 3 && !find(m, n, "Quest Color.gb"), "three left after one moved, not %d", n);
	for (i = 0; i < n; i++) if (!m[i].clash) gbs_move_files(roms, shared, base, &m[i]);
	n = gbs_scan(roms, cache, m, 64);
	CK(n == 1 && m[0].clash, "only the clash left");
	CK(gbs_scan("/tmp/no-such-gbsort", NULL, m, 64) == -1, "no folders: -1");

	/* ---- the Neo Geo Pockets: the same prompt, the same moves ---- */
	snprintf(cmd, sizeof cmd, "rm -rf %s/Roms %s/Saves %s/Cheats %s", base, base, base, cache);
	if (system(cmd)) {}
	put_ngp("Roms/Neo Geo Pocket/Mono.ngp", NULL, 1, 2, 0x00);           /* right */
	put_ngp("Roms/Neo Geo Pocket/Colour.ngc", NULL, 3, 4, 0x10);         /* to Color */
	put_ngp("Roms/Neo Geo Pocket Color/Old.ngc", NULL, 5, 6, 0x00);      /* mono named .ngc: to NGP */
	put_ngp("Roms/Neo Geo Pocket Color/Right.ngc", " LICENSED BY SNK CORPORATION", 7, 8, 0x10); /* right */
	/* Beetle NeoPop's three overrides, each against its header */
	put_ngp("Roms/Neo Geo Pocket/Neo-Neo.ngp", NULL, 0, 16, 0x00);       /* color by the core */
	put_ngp("Roms/Neo Geo Pocket/Cool Cool Jam.ngp", NULL, 4660, 161, 0x00); /* color by the core */
	put_ngp("Roms/Neo Geo Pocket Color/Dokodemo.ngc", NULL, 51, 33, 0x10);   /* mono by the core */
	/* the same catalogs with another sub-catalog: no override */
	put_ngp("Roms/Neo Geo Pocket/Near Miss.ngp", NULL, 0, 17, 0x00);     /* right */
	put_ngp("Roms/Neo Geo Pocket/Not SNK.ngp", "COPYRIGHT BY SOMEONE ELSE...", 1, 1, 0x10); /* left */
	put("Roms/Neo Geo Pocket/Short.ngp", -1);                              /* too short: left */
	put("Roms/Neo Geo Pocket/Quest Color.gb", 0x80);                       /* a Game Boy file: not its list */
	put_ngp("Saves/States/Neo Geo Pocket/Colour.ngc.auto.state", NULL, 0, 0, 0);
	put_ngp("Cheats/Neo Geo Pocket/Colour.cht", NULL, 0, 0, 0);
	/* in a zip: its Neo Geo Pocket file, whatever comes before it */
	put_ngp("zipsrc/Zipped.ngc", NULL, 9, 9, 0x10);
	put("zipsrc/readme.gb", 0x00);
	snprintf(cmd, sizeof cmd, "cd %s/zipsrc && zip -q -X ../Roms/Neo\\ Geo\\ Pocket/Zipped.zip readme.gb Zipped.ngc", base);
	CK(system(cmd) == 0, "a zip made");

	n = gbs_scan(roms, cache, m, 64);
	CK(n == 6, "six Neo Geo Pocket games in the other folder, not %d", n);
	CK((x = find(m, n, "Colour.ngc")) && x->from == gbs_folder(GBS_NGP) && x->to == gbs_folder(GBS_NGPC) &&
	   !x->clash, "a color cartridge goes to Neo Geo Pocket Color");
	CK((x = find(m, n, "Old.ngc")) && !strcmp(x->to, GBS_NGP), "a mono .ngc goes to Neo Geo Pocket");
	CK((x = find(m, n, "Neo-Neo.ngp")) && !strcmp(x->to, GBS_NGPC), "Neo-Neo (0/16) is color, as the core plays it");
	CK((x = find(m, n, "Cool Cool Jam.ngp")) && !strcmp(x->to, GBS_NGPC),
	   "Cool Cool Jam (0x1234/0xA1) is color, as the core plays it");
	CK((x = find(m, n, "Dokodemo.ngc")) && !strcmp(x->to, GBS_NGP), "Dokodemo Mahjong (51/33) is mono, as the core plays it");
	CK((x = find(m, n, "Zipped.zip")) && !strcmp(x->to, GBS_NGPC), "a zip, by its Neo Geo Pocket file");
	CK(!find(m, n, "Mono.ngp") && !find(m, n, "Right.ngc") && !find(m, n, "Near Miss.ngp"),
	   "the right ones are left, LICENSED BY too, and a near miss isn't overridden");
	CK(!find(m, n, "Not SNK.ngp") && !find(m, n, "Short.ngp") && !find(m, n, "Quest Color.gb"),
	   "no SNK header, too short, or not a Neo Geo Pocket file: left");
	for (i = 0; i < n; i++) CK(gbs_is_ngp(m[i].from) && gbs_is_ngp(m[i].to), "%s stays a Neo Geo Pocket's", m[i].file);
	x = find(m, n, "Colour.ngc");
	CK(x && gbs_move_files(roms, shared, base, x), "moved");
	CK(there("Roms/Neo Geo Pocket Color/Colour.ngc") && !there("Roms/Neo Geo Pocket/Colour.ngc"), "the game");
	CK(there("Saves/States/Neo Geo Pocket Color/Colour.ngc.auto.state") &&
	   there("Cheats/Neo Geo Pocket Color/Colour.cht"), "its state and cheats");
	n = gbs_scan(roms, cache, m, 64);
	CK(n == 5 && !find(m, n, "Colour.ngc"), "five left, from the cache, not %d", n);
	CK(!gbs_folder("Neo Geo") && !gbs_folder("Game Boy Advance") && gbs_folder(GBS_NGPC) &&
	   !strcmp(gbs_folder(GBS_NGPC), GBS_NGPC), "the four folders, and no other");

	snprintf(cmd, sizeof cmd, "rm -rf %s", base);
	if (system(cmd)) {}
	if (fails) { printf("gbsort: %d failures\n", fails); return 1; }
	printf("ok: Game Boy and Neo Geo Pocket games found in the other folder and moved with their things\n");
	return 0;
}
