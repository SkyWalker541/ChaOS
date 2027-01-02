/* ChaOS: one game's core options (src/gamecore.h) - the machine from the
 * header, read from files and from zips made here, and PT's settings */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

#include "../src/gamecore.h"

static int fails;
#define CK(c, ...) do { if (!(c)) { printf("  FAIL "); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

static void rom(const char *path, int flag)
{
	unsigned char r[0x8000];
	FILE *f = fopen(path, "wb");
	int i;

	for (i = 0; i < (int)sizeof r; i++) r[i] = (unsigned char)(i * 7);
	r[0x143] = (unsigned char)flag;
	fwrite(r, 1, sizeof r, f);
	fclose(f);
}

static int has(char kv[GC_MAX][GC_LEN], int n, const char *want)
{
	int i;
	for (i = 0; i < n; i++) if (!strcmp(kv[i], want)) return 1;
	return 0;
}

/* ChaOS: a console's shipped core option, "coreopt.TAG.key" or the shared
 * "coreopt..key", as src/db.c's defaults give it: its value, or NULL */
static const char *shipped_opt(const char *tag, const char *key)
{
	static char v[64];
	char line[256], want_t[96], want_s[96];
	FILE *f = fopen("src/db.c", "r");
	const char *got = NULL;

	if (!f) return NULL;
	snprintf(want_t, sizeof want_t, "\"coreopt.%s.%s\"", tag, key);
	snprintf(want_s, sizeof want_s, "\"coreopt..%s\"", key);
	while (!got && fgets(line, sizeof line, f)) {
		char *k = strstr(line, want_t) ? strstr(line, want_t) : strstr(line, want_s), *q;

		if (!k || !(q = strchr(k + 1, '"')) || !(q = strchr(q + 1, '"'))) continue;
		if (sscanf(q, "\"%63[^\"]\"", v) == 1) got = v;
	}
	fclose(f);
	return got;
}

int main(void)
{
	char d[] = "/tmp/gamecore-XXXXXX", p[256], cmd[1024], kv[GC_MAX][GC_LEN];
	int n;

	if (!mkdtemp(d)) return 1;
	snprintf(p, sizeof p, "%s/color.gb", d); rom(p, 0x80);
	snprintf(p, sizeof p, "%s/only.gbc", d); rom(p, 0xC0);
	snprintf(p, sizeof p, "%s/mono.gbc", d); rom(p, 0x00);
	snprintf(p, sizeof p, "%s/sgb.gb", d); rom(p, 0x00);
	snprintf(cmd, sizeof cmd,
	         "cd %s && python3 -c \"import zipfile as z;"
	         "a=z.ZipFile('def.zip','w',z.ZIP_DEFLATED);a.writestr('readme.txt','x'*5000);a.write('color.gb','Game (USA).gb');a.close();"
	         "b=z.ZipFile('sto.zip','w',z.ZIP_STORED);b.write('mono.gbc','m.gbc');b.close()\"", d);
	if (system(cmd)) { printf("no python\n"); return 1; }

	snprintf(p, sizeof p, "%s/color.gb", d);
	CK(gc_cgb_flag(p) == 0x80, "flag from a file");
	/* ChaOS: and from inside a .7z */
	CK(gc_cgb_flag("tools/fixtures/7z/gbc.7z") == 0x80, "flag from a .7z");
	n = gc_options("GBC", p, -1, kv);
	CK(has(kv, n, "mgba_gb_model=Game Boy Color"), "a color .gb plays in color in Game Boy Color");
	n = gc_options("GB", p, -1, kv);
	CK(has(kv, n, "mgba_gb_model=Game Boy Color"), "and in Game Boy too: it is meant to be color");
	snprintf(p, sizeof p, "%s/only.gbc", d);
	n = gc_options("GB", p, -1, kv);
	CK(has(kv, n, "mgba_gb_model=Game Boy Color"), "a Color-only cartridge never meets its refusal screen");
	snprintf(p, sizeof p, "%s/mono.gbc", d);
	n = gc_options("GBC", p, -1, kv);
	CK(has(kv, n, "mgba_gb_model=Game Boy"), "a mono game named .gbc in Game Boy Color stays a Game Boy");
	snprintf(p, sizeof p, "%s/def.zip", d);
	CK(gc_cgb_flag(p) == 0x80, "flag from inside a deflated zip, past a file before it: %d", gc_cgb_flag(p));
	snprintf(p, sizeof p, "%s/sto.zip", d);
	CK(gc_cgb_flag(p) == 0x00, "flag from a stored zip: %d", gc_cgb_flag(p));
	snprintf(p, sizeof p, "%s/none.gb", d);
	n = gc_options("GB", p, -1, kv);
	CK(gc_cgb_flag(p) == -1 && !has(kv, n, "mgba_gb_model=Game Boy") && !has(kv, n, "mgba_gb_model=Game Boy Color"),
	   "unreadable: the folder's own model stands");

	/* PT */
	snprintf(p, sizeof p, "%s/sgb.gb", d);
	n = gc_options("GB", p, 1, kv);
	CK(has(kv, n, "mgba_color_correction=OFF") && has(kv, n, "mgba_interframe_blending=OFF") &&
	   has(kv, n, "mgba_gb_colors=Grayscale"), "PT Game Boy: no correction, no blending, no colorization");
	n = gc_options("GBC", p, 2, kv);
	CK(has(kv, n, "mgba_color_correction=GBC") && has(kv, n, "mgba_interframe_blending=OFF"), "PT Game Boy Color");
	n = gc_options("GBA", "x.gba", 3, kv);
	CK(n == 2 && has(kv, n, "mgba_color_correction=GBA") && has(kv, n, "mgba_interframe_blending=mix_smart"), "PT GBA SP");
	n = gc_options("GBA", "x.gba", 4, kv);
	CK(has(kv, n, "mgba_color_correction=GBA") && has(kv, n, "mgba_interframe_blending=lcd_ghosting"), "PT GBA");
	n = gc_options("GBA", "x.gba", 0, kv);
	CK(n == 0, "PT Manual sets nothing");
	n = gc_options("GBA", "x.gba", -1, kv);
	CK(has(kv, n, "mgba_color_correction=OFF") && has(kv, n, "mgba_interframe_blending=OFF"), "not PT: mGBA's defaults");
	n = gc_options("NES", "x.nes", 1, kv);
	CK(n == 0, "nothing for other consoles");

	/* ChaOS: a PlayStation with crt-lottes-fast draws on PCSX's main
	 * thread (gc_look_options; 2026-12-10, half-drawn frames flashed) */
	n = gc_look_options("PS", 1, kv, 0);
	CK(n == 1 && !strcmp(kv[0], "pcsx_rearmed_gpu_thread_rendering=disabled"),
	   "a heavy look didn't turn PCSX's threaded rendering off");
	n = gc_look_options("PS", 0, kv, 0);
	CK(n == 1 && !strcmp(kv[0], "pcsx_rearmed_gpu_thread_rendering=enabled"),
	   "with no heavy look it isn't put back on");
	n = gc_look_options("SFC", 1, kv, 2);
	CK(n == 2, "another console was given PCSX's option");
	n = gc_look_options("PS", 1, kv, GC_MAX);
	CK(n == GC_MAX, "a full list was overrun");

	/* ChaOS: leaving PT mid-game - the shader turned off (or, before Diatom
	 * 0.9.32, Display Mode off Integer) - puts every core option it set back as a fresh launch
	 * has it. The launcher sends the console's shipped options and then
	 * gc_options(-1); what neither says must be at mGBA's own default, as
	 * at launch. Diatom also sets mgba_gb_colors_preset=0 for PT's Game Boy
	 * (chaos-diatom src/shading.c, core_options). The separate review
	 * (2026-12-10) asked whether Grayscale stayed after PT: it is mGBA's
	 * default, so a GBC or GBA game is as launched; this says so for every
	 * PT system and console, and fails if PT ever sets something more. */
	{
		static const char *const tags[] = { "GB", "GBC", "GBA" };
		static const struct { const char *key, *def; } mgba_default[] = {
			{ "mgba_gb_colors", "Grayscale" },       /* libretro_core_options.h */
			{ "mgba_gb_colors_preset", "0" },
		};
		char pt[GC_MAX + 4][GC_LEN], off[GC_MAX][GC_LEN];
		int t, sys, i, j, np, no;

		/* Game System 0 to 4 (look.c's LP_GAME_SYSTEM). What mGBA gets is
		 * the launcher's (gc_options) and then Diatom's own, which for 0
		 * takes the console's system (Game Boy 1, Color 2, GBA 4) and sets
		 * its colour correction and blending, and for a Game Boy also
		 * Grayscale and preset 0 (chaos-diatom src/shading.c, core_options). */
		static const char *const dcc[5] = { NULL, "OFF", "GBC", "GBA", "GBA" };
		static const char *const dbl[5] = { NULL, "OFF", "OFF", "mix_smart", "lcd_ghosting" };

		for (t = 0; t < 3; t++)
			for (sys = 0; sys <= 4; sys++) {
				int ds = sys ? sys : t == 0 ? 1 : t == 1 ? 2 : 4;

				np = gc_options(tags[t], "x.gba", sys, pt);
				/* gc_options fills at most GC_MAX; pt has room for four more */
				snprintf(pt[np++], GC_LEN, "mgba_color_correction=%s", dcc[ds]);
				snprintf(pt[np++], GC_LEN, "mgba_interframe_blending=%s", dbl[ds]);
				if (ds == 1) {
					snprintf(pt[np++], GC_LEN, "mgba_gb_colors=Grayscale");
					snprintf(pt[np++], GC_LEN, "mgba_gb_colors_preset=0");
				}
				no = gc_options(tags[t], "x.gba", -1, off);
				for (i = 0; i < np; i++) {
					char key[GC_LEN];
					const char *eq = strchr(pt[i], '='), *ship;
					int put_back = 0;

					/* the machine is the game's own, from its header, and
					 * is left as the game started (gm_apply_shader) */
					if (!eq || !strncmp(pt[i], "mgba_gb_model=", 14)) continue;
					snprintf(key, sizeof key, "%.*s", (int)(eq - pt[i]), pt[i]);
					for (j = 0; j < no; j++)
						if (!strncmp(off[j], key, strlen(key)) && off[j][strlen(key)] == '=') put_back = 1;
					if (!put_back && (ship = shipped_opt(tags[t], key))) put_back = 1;
					for (j = 0; !put_back && j < 2; j++)
						if (!strcmp(mgba_default[j].key, key) && !strcmp(mgba_default[j].def, eq + 1))
							put_back = 1;
					CK(put_back, "%s, PT system %d: %s isn't put back when PT is left", tags[t], sys, pt[i]);
				}
			}
		CK(shipped_opt("GB", "mgba_gb_colors") && !strcmp(shipped_opt("GB", "mgba_gb_colors"), "DMG Green"),
		   "the Game Boy shelf's DMG Green, which leaving PT sends again, wasn't found in src/db.c");
	}

	/* ChaOS: which TurboGrafx games are a SuperGrafx's (gc_supergrafx). Nobody's
	 * game is here, so the five's checksums are made: 512 KB or 1 MB of nothing
	 * with the four bytes at its end that give it that CRC. */
	{
		static const struct { unsigned crc; int kb; int is; } G[] = {
			{ 0xb486a8ed, 1024, 1 }, { 0x4c2126b0, 1024, 1 }, { 0x8c4588e2, 1024, 1 }, { 0x1f041166, 512, 1 }, { 0x3b13af61, 512, 1 },
			{ 0xbebfe042, 1024, 0 }, { 0x12345678, 1024, 0 }, { 0xb486a8ec, 1024, 0 },
		};
		static unsigned char big[1024 * 1024 + 512];
		unsigned t[256], i, k, j;
		char p[600], z[1400];

		for (i = 0; i < 256; i++) for (t[i] = i, k = 0; k < 8; k++) t[i] = t[i] & 1 ? t[i] >> 1 ^ 0xEDB88320u : t[i] >> 1;
		for (i = 0; i < sizeof G / sizeof *G; i++) {
			const size_t n = (size_t)G[i].kb * 1024;
			unsigned a, want = ~G[i].crc;
			static const char *const EXT[] = { "pce", "PCE", "sgx" };
			int e, head;
			FILE *f;

			memset(big, 0, sizeof big);
			for (k = 0; k < 4; k++) {       /* back from the CRC wanted, a byte at a time */
				for (j = 0; j < 256 && t[j] >> 24 != want >> 24; j++) ;
				want = (want ^ t[j]) << 8 | j;
			}
			a = ~(unsigned)crc32(0, big + 512, (uInt)(n - 4));
			want ^= a;
			for (k = 0; k < 4; k++) big[512 + n - 4 + k] = (unsigned char)(want >> (8 * k));
			CK(crc32(0, big + 512, (uInt)n) == G[i].crc, "the made game %u has CRC %08lx", i, crc32(0, big + 512, (uInt)n));
			for (e = 0; e < 3; e++) for (head = 0; head < 2; head++) {
				const int is = G[i].is || (e == 2 && G[i].crc != 0xbebfe042);

				snprintf(p, sizeof p, "%s/g.%s", d, EXT[e]);
				f = fopen(p, "wb");
				fwrite(big + (head ? 0 : 512), 1, n + (head ? 512 : 0), f);
				fclose(f);
				CK(gc_supergrafx(p) == is, "%08x as .%s, header %d: %d", G[i].crc, EXT[e], head, gc_supergrafx(p));
				snprintf(z, sizeof z, "cd %s && rm -f g.zip && echo hi > a.txt && zip -q g.zip a.txt g.%s", d, EXT[e]);
				CK(system(z) == 0, "zip");
				snprintf(z, sizeof z, "%s/g.zip", d);
				CK(gc_supergrafx(z) == is, "%08x as .%s in a .zip, header %d", G[i].crc, EXT[e], head);
				remove(p);
			}
		}
		snprintf(p, sizeof p, "%s/none.pce", d);
		CK(!gc_supergrafx(p) && !gc_supergrafx(NULL), "a game that isn't there");
		snprintf(p, sizeof p, "%s/g.cue", d);
		CK(!gc_supergrafx(p), "a disc");
	}

	snprintf(cmd, sizeof cmd, "rm -rf %s", d);
	if (system(cmd)) {}
	if (fails) { printf("gamecore: %d failures\n", fails); return 1; }
	printf("ok: each game's machine from its header, and PT's core settings\n");
	return 0;
}
