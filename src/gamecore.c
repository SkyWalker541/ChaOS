/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: one game's core options - see gamecore.h */
#include "gamecore.h"
#include "../lib/7z/sevenz.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <zlib.h>

static int ends(const char *s, const char *t)
{
	size_t a = strlen(s), b = strlen(t);
	return a >= b && !strcasecmp(s + a - b, t);
}

static int gb_name(const char *n)
{
	return ends(n, ".gb") || ends(n, ".gbc") || ends(n, ".cgb") || ends(n, ".dmg");
}

static unsigned le16(const unsigned char *p) { return p[0] | p[1] << 8; }
static uint32_t le32(const unsigned char *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

static int ngp_name(const char *n)
{
	return ends(n, ".ngp") || ends(n, ".ngc") || ends(n, ".ngpc") || ends(n, ".npc");
}

/* The first file in a zip that `want` names, by its local headers: its first
 * `len` bytes (at most 0x200) into `out`. False if there is none, or it can't
 * be read that far. */
static bool zip_head(FILE *f, int (*want)(const char *), unsigned char *out, size_t len)
{
	unsigned char h[30], in[4096];
	char name[256];

	while (fread(h, 1, 30, f) == 30 && le32(h) == 0x04034b50) {
		unsigned method = le16(h + 8), flags = le16(h + 6);
		uint32_t csize = le32(h + 18);
		unsigned nlen = le16(h + 26), xlen = le16(h + 28);
		size_t k = nlen < sizeof name ? nlen : sizeof name - 1;

		if (fread(name, 1, k, f) != k) return false;
		name[k] = '\0';
		if (fseek(f, (long)(nlen - k) + xlen, SEEK_CUR)) return false;
		if (!want(name)) {
			/* a size known up front, or no walking on */
			if (flags & 8) return false;
			if (fseek(f, (long)csize, SEEK_CUR)) return false;
			continue;
		}
		if (method == 0)
			return fread(out, 1, len, f) == len;
		if (method == 8) {
			z_stream z;
			int r = Z_OK;

			memset(&z, 0, sizeof z);
			if (inflateInit2(&z, -15) != Z_OK) return false;
			z.next_out = out;
			z.avail_out = (uInt)len;
			while (z.avail_out && r == Z_OK) {
				size_t got = fread(in, 1, sizeof in, f);
				if (!got) break;
				z.next_in = in;
				z.avail_in = (uInt)got;
				r = inflate(&z, Z_NO_FLUSH);
			}
			inflateEnd(&z);
			return z.avail_out == 0;
		}
		return false;
	}
	return false;
}

/* The first `len` bytes of a game: the file itself, the first file in a .zip
 * that `want` names, or the largest in a .7z (read whole, up to `max`) */
static bool game_head(const char *rom, int (*want)(const char *), size_t max,
                      unsigned char *out, size_t len)
{
	FILE *f;
	bool ok = false;

	if (!rom) return false;
	if (sevenz_is(rom)) {
		unsigned char *d = NULL;
		size_t n = 0;

		if (sevenz_largest(rom, max, &d, &n, NULL, 0) && n >= len) { memcpy(out, d, len); ok = true; }
		free(d);
		return ok;
	}
	if (!(f = fopen(rom, "rb"))) return false;
	if (ends(rom, ".zip")) ok = zip_head(f, want, out, len);
	else ok = fread(out, 1, len, f) == len;
	fclose(f);
	return ok;
}

int gc_cgb_flag(const char *rom)
{
	unsigned char h[0x144];

	/* ChaOS: a .7z, its game read whole (a Game Boy cartridge is at most 8MB) */
	return game_head(rom, gb_name, 8u * 1024 * 1024, h, sizeof h) ? h[0x143] : -1;
}

int gc_ngp_color(const char *rom)
{
	unsigned char h[0x40];
	unsigned catalog, sub, mode;

	/* a Neo Geo Pocket cartridge is at most 4MB */
	if (!game_head(rom, ngp_name, 4u * 1024 * 1024, h, sizeof h)) return -1;
	/* "COPYRIGHT BY SNK CORPORATION" or " LICENSED BY SNK CORPORATION", as
	 * the console's own BIOS asks of every cartridge: anything else is no
	 * Neo Geo Pocket game, and is left where it is */
	if (memcmp(h + 13, "SNK CORPORATION", 15)) return -1;
	catalog = (unsigned)h[0x20] | (unsigned)h[0x21] << 8;
	sub = h[0x22];
	mode = h[0x23];
	/* Beetle NeoPop's rom_hack: three cartridges whose header says the
	 * wrong thing, put right as the core plays them */
	if (catalog == 0 && sub == 16) mode = 0x10;           /* Neo-Neo! V1.0 (PD): color */
	if (catalog == 4660 && sub == 161) mode = 0x10;       /* Cool Cool Jam SAMPLE (U): color */
	if (catalog == 51 && sub == 33) mode = 0x00;          /* Dokodemo Mahjong (J): mono */
	/* the core plays any mode but 0 in color (mem.c: 0x87E2 from 0x6F95) */
	return mode ? 0x80 : 0x00;
}

int gc_options(const char *tag, const char *rom, int pt_system, char out[GC_MAX][GC_LEN])
{
	int n = 0;
	int gb = tag && (!strcmp(tag, "GB") || !strcmp(tag, "GBC"));
	int gba = tag && !strcmp(tag, "GBA");

#define PUT(...) do { if (n < GC_MAX) snprintf(out[n++], GC_LEN, __VA_ARGS__); } while (0)
	if (gb) {
		int flag = gc_cgb_flag(rom);

		if (flag >= 0)
			PUT("mgba_gb_model=%s", flag & 0x80 ? "Game Boy Color" : "Game Boy");
	}
	if (!gb && !gba) return n;
	switch (pt_system) {
	case 1:
		PUT("mgba_color_correction=OFF");
		PUT("mgba_interframe_blending=OFF");
		PUT("mgba_gb_colors=Grayscale");
		break;
	case 2: PUT("mgba_color_correction=GBC"); PUT("mgba_interframe_blending=OFF"); break;
	case 3: PUT("mgba_color_correction=GBA"); PUT("mgba_interframe_blending=mix_smart"); break;
	case 4: PUT("mgba_color_correction=GBA"); PUT("mgba_interframe_blending=lcd_ghosting"); break;
	case 0: break;
	default:
		/* not PT: mGBA's own defaults, said, so a change in a game undoes */
		PUT("mgba_color_correction=OFF");
		PUT("mgba_interframe_blending=OFF");
		break;
	}
#undef PUT
	return n;
}

int gc_look_options(const char *tag, int heavy_look, char out[GC_MAX][GC_LEN], int n)
{
	if (!tag || strcmp(tag, "PS") || n < 0 || n >= GC_MAX) return n;
	snprintf(out[n++], GC_LEN, "pcsx_rearmed_gpu_thread_rendering=%s",
	         heavy_look ? "disabled" : "enabled");
	return n;
}
